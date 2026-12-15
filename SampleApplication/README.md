This project simulates an application running in the remote machine to which the user RDPs into. 

We do the following in the project (`main.cpp`),
  1. Open a dynamic virtual channel named `SamplePluginChannel` using the `WTSVirtualChannelOpenEx` API
     with `WTS_CHANNEL_OPTION_DYNAMIC`.
  2. Ask the user which demo to run:
     ```
     Select one of the following:
       1. Add 2 numbers (the plugin on the client side adds them and sends back the sum)
       2. Ping pong (the plugin on the client side keeps sending echo 1, echo 2, ... until you stop it)
     ```
  3. Send a command to the plugin on the client side by writing to the virtual channel using the
     `WTSVirtualChannelWrite` API (`Utils::WriteToVirtualChannel`):
     * Mode 1 sends `ADD <first> <second>`.
     * Mode 2 sends `PINGPONG`.
  4. Read the replies on a separate thread using the `WTSVirtualChannelRead` API (`Utils::ReadFromVirtualChannel`):
     * Mode 1 reads a single reply, for example `3 + 4 = 7`, and stops.
     * Mode 2 keeps reading `echo 1`, `echo 2`, ... until the user presses a key, which sets a stop flag.
       Each read waits at most 500 ms, so the stop flag is noticed even when no data arrives.
  5. Finally it closes the virtual channel with `WTSVirtualChannelClose`. Closing the channel makes the RDP
     client call `IWTSVirtualChannelCallback::OnClose` in the plugin, which stops the plugin's echo loop.

# Why the 8-byte header is stripped on read
The plugin writes plain text with `IWTSVirtualChannel::Write`. For a dynamic virtual channel the Remote Desktop
stack puts a `CHANNEL_PDU_HEADER` (`UINT32 length; UINT32 flags;`, from `pchannel.h`) in front of every chunk
that `WTSVirtualChannelRead` returns. `Utils::ReadFromVirtualChannel` therefore:
  1. Uses a buffer of `CHANNEL_PDU_LENGTH` bytes (the largest chunk, 1600 bytes, plus the header).
  2. Skips the first 8 bytes when `header->length` equals the number of bytes left after the header, which
     means the whole message arrived in this one chunk.
  3. Builds the string from the explicit byte count, since the payload is not null-terminated.

Without this, the binary header bytes (which usually contain `0x00`) are printed in front of the text and the
null byte cuts the text off.

# Links:
1. https://learn.microsoft.com/en-us/windows/win32/termserv/virtual-channel-server-application
2. https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/nf-wtsapi32-wtsvirtualchannelread