#include "pch.h"
#include "Utils.h"
#include <pchannel.h> // CHANNEL_PDU_HEADER, CHANNEL_PDU_LENGTH

using namespace std;

void Utils::ReadFromVirtualChannel(HANDLE hChannel, bool readContinuously, const atomic<bool>& stopRequested)
{
    // Big enough for the largest chunk one read can return: CHANNEL_CHUNK_LENGTH (1600) bytes of data
    // plus the 8-byte CHANNEL_PDU_HEADER described below.
    char buffer[CHANNEL_PDU_LENGTH] = { 0 };
    DWORD bytesRead = 0;

    while (!stopRequested) {
        // Wait up to 500 ms for data, so a stop request is noticed even when the plugin is quiet.
        if (WTSVirtualChannelRead(hChannel, 500, buffer, sizeof(buffer), &bytesRead)) {
            // Why strip a header: the plugin writes plain text with IWTSVirtualChannel::Write, but for a
            // dynamic virtual channel the Remote Desktop stack puts a CHANNEL_PDU_HEADER { length; flags; }
            // (8 bytes) in front of every chunk that WTSVirtualChannelRead returns. See the BufferSize and
            // Buffer remarks in https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsvirtualchannelread
            // Without stripping it, the header's binary bytes (often containing 0x00) are printed in front
            // of the text, and a null byte cuts the text off.
            const char* payload = buffer;
            DWORD payloadBytes = bytesRead;

            if (bytesRead >= sizeof(CHANNEL_PDU_HEADER)) {
                auto* header = reinterpret_cast<const CHANNEL_PDU_HEADER*>(buffer);
                // header->length is the size of the data after the header. When it matches what is left in
                // this read, the whole message arrived in this one chunk, so the header can be skipped.
                if (header->length == bytesRead - sizeof(CHANNEL_PDU_HEADER)) {
                    payload += sizeof(CHANNEL_PDU_HEADER);
                    payloadBytes -= sizeof(CHANNEL_PDU_HEADER);
                }
            }

            // Use the explicit byte count: the payload is not null-terminated.
            string result(payload, payloadBytes);
            cout << "Message '" << result << "' received from the plugin. "
                      << payloadBytes << " bytes of payload (" << bytesRead
                      << " bytes on the wire including the 8-byte channel header)." << endl;

            if (!readContinuously) {
                break;
            }
        }
        else {
            DWORD error = GetLastError();
            // No data arrived within the time-out, keep waiting.
            if (error == ERROR_NO_DATA || error == WAIT_TIMEOUT || error == ERROR_IO_INCOMPLETE) {
                continue;
            }
            cerr << "Failed to read from channel. Error: " << error << endl;
            break;
        }
    }
}

void Utils::WriteToVirtualChannel(HANDLE hChannel, const string& message)
{
    DWORD bytesWritten = 0;
    PCHAR pMessage = const_cast<PCHAR>(message.data());

    if (!WTSVirtualChannelWrite(hChannel, pMessage, message.size(), &bytesWritten)) {
        cerr << "Failed to write data. Error: " << GetLastError() << endl;
    }
    else {
        cout << "Message '" << message << "' sent to plugin. " << bytesWritten << " bytes of data written." << endl;
    }
}
