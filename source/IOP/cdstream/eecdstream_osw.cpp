// the CD image streaming layer. a reader thread and semaphores, and overlapped file reads that CdStreamInit turns off
// when a test read fails. MemoryMgr.h before windows.h, whose MoveMemory macro would rename CMemoryMgr::MoveMemory
#include "../../Core/dma.h"
#include "../../RwStuff/MemoryMgr.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "CdStream.h"


typedef struct
{
    unsigned int posn;
    unsigned int size;
    void *pBuffer;
    char dmaToEE;
    char sync;
    char loading;
    int error;
    HANDLE semaphore;
    HANDLE hImgFile;
    OVERLAPPED field_1c;  // the overlapped read's position and state
} CdStreamReadInfo;

// A ring buffer of channel ids waiting for the stream thread; one slot more than the channels, so first == last
// always means empty
typedef struct
{
    int *pMem;
    int first;
    int last;
    int size;
} Queue;

char gCdImageNames[MAX_CDIMAGES][64];
int openStreamCount;
static int gNumChannels;
static HANDLE gImgHandleArray[MAX_CDIMAGES];
static HANDLE cdThread;
HANDLE cdSemaphore;
DWORD streamingThreadId;
static CdStreamReadInfo *gpReadInfo;
static Queue gChannelRequestQ;
BOOL overlappedIO;  // without the thread, reads are overlapped
BOOL streamingInitialized;  // the reader thread runs the reads
DWORD streamCreateFlags;  // CreateFileA's flags for the images, besides FILE_FLAG_RANDOM_ACCESS and read-only
static int lastPosnRead = 0;

int32 GetGTA3ImgSize()
{
    return GetFileSize(gImgHandleArray[0], NULL);
}

void CdStreamShutdown()
{
    if (streamingInitialized)
    {
        LocalFree(gChannelRequestQ.pMem);
        CloseHandle(cdSemaphore);
        CloseHandle(cdThread);

        {
            int32 i;

            for (i = 0; i < gNumChannels; i++)
                CloseHandle(gpReadInfo[i].semaphore);
        }
    }

    LocalFree(gpReadInfo);
}

int CdStreamGetStatus(int cid)
{
    volatile CdStreamReadInfo *pReadInfo = &gpReadInfo[cid];
    int error;

    if (streamingInitialized)
    {
        if (pReadInfo->loading)
            return CDSTREAM_STATUS_READING;

        if (pReadInfo->size)
            return CDSTREAM_STATUS_QUEUED;

        if (pReadInfo->error)
        {
            error = pReadInfo->error;
            pReadInfo->error = 0;
            return error;
        }
    }
    else if (overlappedIO)
    {
        return WaitForSingleObjectEx(pReadInfo->hImgFile, 0, TRUE) != WAIT_OBJECT_0 ? CDSTREAM_STATUS_READING : 0;
    }

    return 0;
}

int CdStreamGetLastPosn()
{
    return lastPosnRead;
}

int CdStreamSync(int cid)
{
    volatile CdStreamReadInfo *pReadInfo = &gpReadInfo[cid];

    if (streamingInitialized)
    {
        if (pReadInfo->size)
        {
            pReadInfo->sync = true;
            WaitForSingleObject(pReadInfo->semaphore, INFINITE);
        }

        pReadInfo->loading = false;
        return pReadInfo->error;
    }

    if (overlappedIO && pReadInfo->hImgFile)
    {
        DWORD BytesRead;

        return GetOverlappedResult(pReadInfo->hImgFile, &gpReadInfo[cid].field_1c, &BytesRead, TRUE) == TRUE
                   ? 0
                   : CDSTREAM_STATUS_READ_ERROR;
    }

    return 0;
}

void AddToQueue(Queue *pQ, int value)
{
    pQ->pMem[pQ->last] = value;
    pQ->last = (pQ->last + 1) % pQ->size;
}

int GetFirstInQueue(Queue *pQ)
{
    int value;

    if (pQ->first == pQ->last)
        return -1;

    value = pQ->pMem[pQ->first];
    return value;
}

int GetLastInQueue(Queue *pQ)
{
    int i;

    if (pQ->first == pQ->last)
        return -1;

    i = pQ->last - 1;
    if (i == -1)
        i = pQ->size - 1;

    return pQ->pMem[i];
}

void RemoveFirstInQueue(Queue *pQ)
{
    if (pQ->first == pQ->last)
        return;

    pQ->first = (pQ->first + 1) % pQ->size;
}

DWORD WINAPI CdStreamThread(LPVOID data)
{
    volatile CdStreamReadInfo *pReadInfo;
    DWORD BytesRead;
    DWORD BytesTransferred;
    int32 i;

    while (true)
    {
        WaitForSingleObject(cdSemaphore, INFINITE);

        i = GetFirstInQueue(&gChannelRequestQ);
        pReadInfo = &gpReadInfo[i];
        gpReadInfo[i].loading = true;

        if (pReadInfo->error == 0)
        {
            if (overlappedIO)
            {
                pReadInfo->field_1c.Offset = pReadInfo->posn * CDSTREAM_SECTOR_SIZE;
                if (ReadFile(pReadInfo->hImgFile, pReadInfo->pBuffer, pReadInfo->size * CDSTREAM_SECTOR_SIZE, NULL,
                             (LPOVERLAPPED)&pReadInfo->field_1c) == TRUE)
                    pReadInfo->error = 0;
                else if (GetLastError() == ERROR_IO_PENDING)
                    pReadInfo->error = GetOverlappedResult(pReadInfo->hImgFile, (LPOVERLAPPED)&pReadInfo->field_1c,
                                                           &BytesTransferred, TRUE) == TRUE
                                           ? 0
                                           : CDSTREAM_STATUS_READ_ERROR;
                else
                    pReadInfo->error = CDSTREAM_STATUS_READ_ERROR;
            }
            else
            {
                SetFilePointer(pReadInfo->hImgFile, pReadInfo->posn * CDSTREAM_SECTOR_SIZE, NULL, FILE_BEGIN);
                pReadInfo->error = ReadFile(pReadInfo->hImgFile, pReadInfo->pBuffer,
                                            pReadInfo->size * CDSTREAM_SECTOR_SIZE, &BytesRead, NULL)
                                       ? 0
                                       : CDSTREAM_STATUS_READ_ERROR;
            }
        }

        RemoveFirstInQueue(&gChannelRequestQ);

        pReadInfo->size = 0;
        if (pReadInfo->sync)
            ReleaseSemaphore(pReadInfo->semaphore, 1, NULL);
        pReadInfo->loading = false;
    }
}

void CdStreamRemoveImages()
{
    {
        int i;

        for (i = 0; i < gNumChannels; i++)
            CdStreamSync(i);
    }

    {
        int i;

        for (i = 0; i < openStreamCount; i++)
        {
            SetLastError(0);
            if (gImgHandleArray[i])
                CloseHandle(gImgHandleArray[i]);
            gImgHandleArray[i] = NULL;
            gCdImageNames[i][0] = '\0';
        }
    }

    openStreamCount = 0;
}

void CdStreamSuspend()
{
    int i;

    for (i = 0; i < openStreamCount; i++)
    {
        SetLastError(0);
        if (gImgHandleArray[i])
            CloseHandle(gImgHandleArray[i]);
    }
}

void CdStreamResume()
{
    int i;

    for (i = 0; i < openStreamCount; i++)
    {
        SetLastError(0);
        if (gCdImageNames[i][0])
            gImgHandleArray[i] = CreateFileA(gCdImageNames[i], GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                             streamCreateFlags | FILE_FLAG_RANDOM_ACCESS | FILE_ATTRIBUTE_READONLY,
                                             NULL);
    }
}

int CdStreamOpen(const char *pFilename, bool bUseHardDrive)
{
    int i;

    for (i = 0; i < MAX_CDIMAGES; i++)
    {
        if (gImgHandleArray[i] == NULL)
            break;
    }

    // original bug: with all MAX_CDIMAGES slots in use, i is 32 and this writes past the end of gImgHandleArray
    SetLastError(0);
    gImgHandleArray[i] = CreateFileA(pFilename, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                     streamCreateFlags | FILE_FLAG_RANDOM_ACCESS | FILE_ATTRIBUTE_READONLY, NULL);

    if (gImgHandleArray[i] == INVALID_HANDLE_VALUE)
        return 0;

    strcpy(gCdImageNames[i], pFilename);

    // the handle is the image's index in the top 8 bits of a stream position
    return i << CDSTREAM_IMAGE_SHIFT;
}

bool CdStreamClose(int32 image)
{
    int32 i = image >> CDSTREAM_IMAGE_SHIFT;

    if (gImgHandleArray[i] == NULL)
        return false;

    SetLastError(0);
    CloseHandle(gImgHandleArray[i]);
    gImgHandleArray[i] = NULL;
    gCdImageNames[i][0] = '\0';

    return true;
}

void CdStreamInitThread()
{
    SetLastError(0);

    {
        int i;

        for (i = 0; i < gNumChannels; i++)
        {
            gpReadInfo[i].semaphore = CreateSemaphoreA(NULL, 0, 2, NULL);
            if (gpReadInfo[i].semaphore == NULL)
            {
                printf("%s: failed to create sync semaphore\n", "cdvd_stream");
                return;
            }
        }
    }

    gChannelRequestQ.pMem = (int *)LocalAlloc(LMEM_ZEROINIT, sizeof(int) * (gNumChannels + 1));
    gChannelRequestQ.first = 0;
    gChannelRequestQ.last = 0;
    gChannelRequestQ.size = gNumChannels + 1;

    cdSemaphore = CreateSemaphoreA(NULL, 0, 5, "CdStream");
    if (cdSemaphore == NULL)
    {
        printf("%s: failed to create stream semaphore\n", "cdvd_stream");
        return;
    }

    cdThread = CreateThread(NULL, 0x10000, CdStreamThread, NULL, CREATE_SUSPENDED, &streamingThreadId);
    if (cdThread == NULL)
    {
        printf("%s: failed to create streaming thread\n", "cdvd_stream");
        return;
    }

    SetThreadPriority(cdThread, GetThreadPriority(GetCurrentThread()));
    ResumeThread(cdThread);
}

int CdStreamRead(int cid, void *pBuffer, unsigned int posn, unsigned int size)
{
    volatile CdStreamReadInfo *pReadInfo = &gpReadInfo[cid];

    lastPosnRead = posn + size;

    HANDLE hFile = gImgHandleArray[posn >> CDSTREAM_IMAGE_SHIFT];
    posn &= CDSTREAM_SECTOR_MASK;

    pReadInfo->hImgFile = hFile;

    SetLastError(0);

    if (streamingInitialized)
    {
        if (pReadInfo->size || pReadInfo->loading)
            return 0;

        pReadInfo->error = 0;
        pReadInfo->posn = posn;
        pReadInfo->size = size;
        pReadInfo->pBuffer = pBuffer;
        pReadInfo->sync = false;

        AddToQueue(&gChannelRequestQ, cid);

        if (!ReleaseSemaphore(cdSemaphore, 1, NULL))
            printf("Signal Sema Error\n");

        return 1;
    }

    if (overlappedIO)
    {
        gpReadInfo[cid].field_1c.Offset = posn * CDSTREAM_SECTOR_SIZE;
        if (ReadFile(hFile, pBuffer, size * CDSTREAM_SECTOR_SIZE, NULL, &gpReadInfo[cid].field_1c) ||
            GetLastError() == ERROR_IO_PENDING)
            return 1;
        return 0;
    }

    SetFilePointer(hFile, posn * CDSTREAM_SECTOR_SIZE, NULL, FILE_BEGIN);
    {
        DWORD BytesRead;

        return ReadFile(hFile, pBuffer, size * CDSTREAM_SECTOR_SIZE, &BytesRead, NULL);
    }
}

void CdStreamInit(int numChannels)
{
    char *pTempBuffer;
    int rt;
    DWORD SectorsPerCluster, BytesPerSector, NumberOfFreeClusters, TotalNumberOfClusters;

    {
        int i;

        for (i = 0; i < MAX_CDIMAGES; i++)
        {
            gImgHandleArray[i] = NULL;
            gCdImageNames[i][0] = '\0';
        }
    }

    GetDiskFreeSpaceA(NULL, &SectorsPerCluster, &BytesPerSector, &NumberOfFreeClusters, &TotalNumberOfClusters);

    streamCreateFlags = 0;
    if (BytesPerSector <= CDSTREAM_SECTOR_SIZE)
        streamCreateFlags = FILE_FLAG_NO_BUFFERING;

    overlappedIO = TRUE;
    streamCreateFlags |= FILE_FLAG_OVERLAPPED;
    streamingInitialized = FALSE;

    pTempBuffer = (char *)CMemoryMgr::MallocAlign(CDSTREAM_SECTOR_SIZE, BytesPerSector, 0);

    SetLastError(0);

    openStreamCount = 0;
    gNumChannels = numChannels;
    gpReadInfo = (CdStreamReadInfo *)LocalAlloc(LMEM_ZEROINIT, sizeof(CdStreamReadInfo) * numChannels);

    CdStreamOpen("MODELS\\GTA3.IMG", false);
    rt = CdStreamRead(0, pTempBuffer, 0, 1);
    CdStreamRemoveImages();

    if (rt == 1)
    {
        streamingInitialized = TRUE;
    }
    else
    {
        streamingInitialized = TRUE;
        overlappedIO = FALSE;
        streamCreateFlags &= ~FILE_FLAG_OVERLAPPED;
    }

    CdStreamInitThread();
    CMemoryMgr::FreeAlign(pTempBuffer);
}
