#include "pch.h"
#include <sstream>
#include "IWTSVirtualChannelCallbackImpl.h"
#include "IWTSWindowChangedCallbackImpl.h"

using namespace std;

CToyPluginVirtualChannelCallbackImpl::CToyPluginVirtualChannelCallbackImpl(
    ComPtr<IWTSVirtualChannel> channel, ComPtr<IWTSWindowInfoService> pWindowInfoService) 
    : _pChannel(channel), _pWindowInfoService(pWindowInfoService)
{
    _pWindowChangedCallback = Make<CToyPluginWindowChangedCallbackImpl>();
}

CToyPluginVirtualChannelCallbackImpl::~CToyPluginVirtualChannelCallbackImpl()
{
    // Must finish before the process can exit: WRL only lowers the object count after this destructor returns.
    RequestEchoLoopStop();
    if (_echoThread.joinable())
    {
        _echoThread.join();
    }
}

IFACEMETHODIMP CToyPluginVirtualChannelCallbackImpl::OnDataReceived(ULONG cbSize, BYTE* pBuffer)
{
    // The buffer is NOT null-terminated, so build a string from the exact byte count.
    string data(reinterpret_cast<char*>(pBuffer), cbSize);
    Log("Plugin received: " + data);

    // SampleApplication sends one of these commands:
    //   "ADD <first> <second>" -> reply once with the sum.
    //   "PINGPONG"             -> keep sending "echo 1", "echo 2", ... until the channel closes.
    istringstream iss(data);
    string command;
    iss >> command;

    if (command == "ADD")
    {
        int firstNumber = 0;
        int secondNumber = 0;
        iss >> firstNumber >> secondNumber;
        int sum = firstNumber + secondNumber;

        string response = to_string(firstNumber) + " + " + to_string(secondNumber) + " = " + to_string(sum);
        Log("Plugin computed sum: " + response);
        HRESULT hr = _pChannel->Write(static_cast<ULONG>(response.size()), reinterpret_cast<BYTE*>(response.data()), nullptr);
        if (FAILED(hr))
        {
            Log(L"IWTSVirtualChannel::Write", hr);
        }
    }
    else if (command == "PINGPONG")
    {
        StartEchoLoop();
    }
    else
    {
        Log("Plugin received an unknown command: " + command);
    }

    // Note: We are passing a nullptr here since, this is just a sample. In real world scenario, you should pass a valid HWND of the window which we want to track.
    _pWindowInfoService->SubscribeWindowChanged(nullptr, _pWindowChangedCallback.Get());
    return S_OK;
}

IFACEMETHODIMP CToyPluginVirtualChannelCallbackImpl::OnClose(void)
{
    // Only signal here; the thread is joined in the destructor so this call returns to the client right away.
    RequestEchoLoopStop();
    return S_OK;
}

void CToyPluginVirtualChannelCallbackImpl::StartEchoLoop()
{
    lock_guard<mutex> lock(_echoMutex);
    if (_echoThread.joinable() || _echoStopRequested)
    {
        Log("Echo loop already running or channel closing, ignoring PINGPONG");
        return;
    }
    _echoThread = thread(&CToyPluginVirtualChannelCallbackImpl::EchoLoop, this);
}

void CToyPluginVirtualChannelCallbackImpl::RequestEchoLoopStop()
{
    {
        lock_guard<mutex> lock(_echoMutex);
        _echoStopRequested = true;
    }
    _echoStopSignal.notify_all();
}

void CToyPluginVirtualChannelCallbackImpl::EchoLoop()
{
    // _pChannel is a proxy to the client's channel object. The process lives in the multithreaded
    // apartment (see main.cpp), so this new thread joins it before calling through the proxy.
    HRESULT hrInit = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    Log(L"EchoLoop CoInitializeEx", hrInit);
    Log("Echo loop started");

    for (unsigned long counter = 1; ; ++counter)
    {
        string message = "echo " + to_string(counter);
        HRESULT hr = _pChannel->Write(static_cast<ULONG>(message.size()), reinterpret_cast<BYTE*>(message.data()), nullptr);
        if (FAILED(hr))
        {
            // The channel is gone (for example the client disconnected), so there is nobody to send to.
            Log(L"EchoLoop IWTSVirtualChannel::Write", hr);
            break;
        }
        Log("Plugin sent: " + message);

        unique_lock<mutex> lock(_echoMutex);
        if (_echoStopSignal.wait_for(lock, chrono::seconds(1), [this] { return _echoStopRequested; }))
        {
            break;
        }
    }

    Log("Echo loop stopped");
    if (SUCCEEDED(hrInit))
    {
        CoUninitialize();
    }
}
