#include "AEWaveDecoder.h"
#include <stdio.h>
#include "../Core/dma.h"

// real names unknown
#define SUPPORTED_BITS_PER_SAMPLE 16
#define SUPPORTED_CHANNELS 2
#define BYTES_PER_SAMPLE (SUPPORTED_BITS_PER_SAMPLE / 8)
#define BYTES_PER_FRAME (BYTES_PER_SAMPLE * SUPPORTED_CHANNELS)
#define MIN_STREAM_LENGTH_MS 7000

CAEWaveDecoder::CAEWaveDecoder(CAEDataStream *stream) : CAEStreamingDecoder(stream),
    m_bInitialised(false),
    m_pStream(stream)
{
}

CAEWaveDecoder::~CAEWaveDecoder()
{
}

long int CAEWaveDecoder::FillBuffer(void *dest, long unsigned int destSize)
{
    return (long)m_pStream->FillBuffer(dest, destSize);
}

bool CAEWaveDecoder::Initialise()
{
    m_bInitialised = false;

    UInt32 read = (UInt32)m_pStream->FillBuffer(&m_header, sizeof(WaveHeader));

    if (read == sizeof(WaveHeader))
    {
        if (m_header.BitsPerSample == SUPPORTED_BITS_PER_SAMPLE && m_header.wChnls == SUPPORTED_CHANNELS)
        {
            m_bInitialised = true;

            if (GetStreamLengthMs() < MIN_STREAM_LENGTH_MS)
                m_bInitialised = false;
        }
    }

    return m_bInitialised;
}

long int CAEWaveDecoder::GetSampleRate()
{
    if (m_bInitialised)
        return m_header.dwSRate;

    return -1;
}

long int CAEWaveDecoder::GetStreamLengthMs()
{
    if (m_bInitialised)
        return (long int)((float)m_header.dwDataSize / (float)(m_header.dwSRate * BYTES_PER_FRAME) * 1000.0f);

    return -1;
}

long int CAEWaveDecoder::GetStreamPlayTimeMs()
{
    if (m_bInitialised)
        return (long int)((float)(m_pStream->GetCurrentPosition() - sizeof(WaveHeader)) /
                          (float)(m_header.dwSRate * BYTES_PER_FRAME) * 1000.0f);

    return -1;
}

void CAEWaveDecoder::SetCursor(long unsigned int ms)
{
    if (!m_bInitialised)
        return;

    long int pos = (long int)(((float)ms / 1000.0f) * (float)(m_header.dwSRate * BYTES_PER_FRAME) + sizeof(WaveHeader));
#if defined(GTA_FIXES)
    pos -= (pos - (long int)sizeof(WaveHeader)) % BYTES_PER_FRAME;
#else
    pos += pos % BYTES_PER_SAMPLE;
#endif

    m_pStream->Seek(pos, SEEK_SET);
}
