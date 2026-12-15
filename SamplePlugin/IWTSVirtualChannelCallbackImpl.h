#pragma once
#include "pch.h"
#include <wrl.h>
#include <condition_variable>
#include <mutex>
#include <thread>
#include "../MidlGeneratedFiles/IWTSPlugin_h.h"

using namespace Microsoft::WRL;

class CToyPluginVirtualChannelCallbackImpl
    : public RuntimeClass<RuntimeClassFlags<ClassicCom>, IWTSVirtualChannelCallback>
{
private:
    ComPtr<IWTSVirtualChannel> _pChannel;
    ComPtr<IWTSWindowInfoService> _pWindowInfoService;
    ComPtr<IWTSWindowChangedCallback> _pWindowChangedCallback;

    // Ping pong mode: a background thread keeps writing "echo 1", "echo 2", ... until the channel closes.
    // The thread only uses a raw "this" (no COM reference), so it never keeps this object or the process alive.
    std::thread _echoThread;
    std::mutex _echoMutex;
    std::condition_variable _echoStopSignal;
    bool _echoStopRequested = false;

    void StartEchoLoop();
    void RequestEchoLoopStop();
    void EchoLoop();

public:
    CToyPluginVirtualChannelCallbackImpl(
        ComPtr<IWTSVirtualChannel> channel, 
        ComPtr<IWTSWindowInfoService> pWindowInfoService);
    ~CToyPluginVirtualChannelCallbackImpl();

    // Inherited via RuntimeClass
    IFACEMETHODIMP OnDataReceived(ULONG cbSize, BYTE* pBuffer) override;
    IFACEMETHODIMP OnClose(void) override;
};