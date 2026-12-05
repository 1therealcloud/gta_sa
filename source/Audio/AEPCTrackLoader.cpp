// stream track loader
#include "AETrackLoader.h"
#include "../Core/FileMgr.h"
#include "../RwStuff/MemoryMgr.h"
#include "AEDataStream.h"
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

// getDvdGamePath
#include "../win/osw.h"

CAETrackLoader::CAETrackLoader()
    : m_bInitialised(false),
      m_pDvdGamePath(NULL)
{
}

CAETrackLoader::~CAETrackLoader()
{
    if (m_bInitialised)
    {
        CMemoryMgr::Free(m_pTrackLookupTable);
        CMemoryMgr::Free(m_pStreamPackTable);
    }

    if (m_pDvdGamePath)
        delete[] m_pDvdGamePath;
}

bool CAETrackLoader::Initialise()
{
    if (!LoadStreamPackTable())
        return false;

    if (!LoadTrackLookupTable())
        return false;

    m_bStreamsOnDvd = false;

    char *fileName = new char[lstrlenA(m_pStreamPackTable->BaseFilename) + 47];

    lstrcpyA(fileName, "AUDIO\\STREAMS\\");
    lstrcatA(fileName, m_pStreamPackTable->BaseFilename);

    s_native hFile = CFileMgr::OpenFile(fileName, "r");

    bool bFound = false;

    if (hFile > 0)
    {
        m_bStreamsOnDvd = false;
        CFileMgr::CloseFile(hFile);
        bFound = true;
    }
    else
    {
        m_pDvdGamePath = getDvdGamePath();

        if (m_pDvdGamePath)
        {
            lstrcpyA(fileName, m_pDvdGamePath);
            lstrcatA(fileName, "AUDIO\\STREAMS\\");
            lstrcatA(fileName, m_pStreamPackTable->BaseFilename);

            hFile = CFileMgr::OpenFile(fileName, "r");

            if (hFile > 0)
            {
                m_bStreamsOnDvd = true;
                CFileMgr::CloseFile(hFile);
                bFound = true;
            }
        }
    }

    if (bFound)
    {
        delete[] fileName;

        m_bInitialised = true;

        return true;
    }

    delete[] fileName;

    return false;
}

bool CAETrackLoader::LoadStreamPackTable()
{
    DWORD dwSize;
    HANDLE file = CreateFileA("AUDIO\\CONFIG\\STRMPAKS.DAT", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);

    if (file == INVALID_HANDLE_VALUE)
        return false;

    dwSize = GetFileSize(file, NULL);

    m_pStreamPackTable = (tStreamPackFile *)CMemoryMgr::Malloc(dwSize, 0);

    ReadFile(file, m_pStreamPackTable, dwSize, &dwSize, NULL);

    CloseHandle(file);

    m_numPacks = dwSize / sizeof(tStreamPackFile);

    return true;
}

bool CAETrackLoader::LoadTrackLookupTable()
{
    DWORD dwRead;
    HANDLE file = CreateFileA("AUDIO\\CONFIG\\TRAKLKUP.DAT", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);

    if (file == INVALID_HANDLE_VALUE)
        return false;

    DWORD dwSize = GetFileSize(file, NULL);

    m_pTrackLookupTable = (tTrackLookup *)CMemoryMgr::Malloc(dwSize, 0);

    ReadFile(file, m_pTrackLookupTable, dwSize, &dwRead, NULL);

    m_numTracks = dwSize / sizeof(tTrackLookup);

    CloseHandle(file);

    return true;
}

CAEDataStream *CAETrackLoader::GetDataStream(unsigned int TrackID)
{
    char *fileName;

    if (TrackID >= m_numTracks)
        return NULL;

    if (m_pTrackLookupTable[TrackID].PackFile > m_numPacks)
        return NULL;

    unsigned int size;

    if (m_bStreamsOnDvd)
        size = lstrlenA(m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename) +
               lstrlenA(m_pDvdGamePath) + 21;
    else
        size = lstrlenA(m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename) + 21;

    fileName = new char[size];

    if (m_bStreamsOnDvd)
    {
        lstrcpyA(fileName, m_pDvdGamePath);
        lstrcatA(fileName, "AUDIO\\STREAMS\\");
    }
    else
        lstrcpyA(fileName, "AUDIO\\STREAMS\\");

    lstrcatA(fileName, m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename);

    CAEDataStream *stream =
        new CAEDataStream(TrackID, fileName, m_pTrackLookupTable[TrackID].FileOffset + sizeof(tTrackHeader),
                          m_pTrackLookupTable[TrackID].NumBytes, true);

    CFileMgr::SetDir("");

    if (!stream->Initialise())
    {
        if (stream)
            delete stream;

        stream = NULL;
    }

    return stream;
}

tTrackHeader *CAETrackLoader::ReadTrackHeader(unsigned int TrackID)
{
    char *fileName;

    if (TrackID > m_numTracks)
        return NULL;

    if (m_pTrackLookupTable[TrackID].PackFile > m_numPacks)
        return NULL;

    int size;

    if (m_bStreamsOnDvd)
        size = lstrlenA(m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename) +
               lstrlenA(m_pDvdGamePath) + 21;
    else
        size = lstrlenA(m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename) + 21;

    fileName = new char[size];

    if (m_bStreamsOnDvd)
    {
        lstrcpyA(fileName, m_pDvdGamePath);
        lstrcatA(fileName, "AUDIO\\STREAMS\\");
    }
    else
        lstrcpyA(fileName, "AUDIO\\STREAMS\\");

    lstrcatA(fileName, m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename);

    tTrackHeader *header = new tTrackHeader;

    CAEDataStream *stream = new CAEDataStream(TrackID, fileName, m_pTrackLookupTable[TrackID].FileOffset,
                                              m_pTrackLookupTable[TrackID].NumBytes, true);

    stream->Initialise();
    stream->FillBuffer(header, sizeof(tTrackHeader));

    if (stream)
        delete stream;

    return header;
}

bool CAETrackLoader::isCurrentAudioStreamAvailable()
{
    char fileName[MAX_PATH];

    m_pDvdGamePath = getDvdGamePath();

    if (m_pDvdGamePath)
    {
        lstrcpyA(fileName, m_pDvdGamePath);
        lstrcatA(fileName, "AUDIO\\STREAMS\\");
        lstrcatA(fileName, m_pStreamPackTable->BaseFilename);

        s_native hFile = CFileMgr::OpenFile(fileName, "r");

        if (hFile > 0)
        {
            m_bStreamsOnDvd = true;
            CFileMgr::CloseFile(hFile);
        }
        else
            m_bStreamsOnDvd = false;
    }
    else
        m_bStreamsOnDvd = false;

    return m_bStreamsOnDvd;
}
