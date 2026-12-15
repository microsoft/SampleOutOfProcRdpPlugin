#include "pch.h"
#include "ToyPluginImpl.h"
#include "IWTSVirtualChannelCallbackImpl.h"
#include "../MidlGeneratedFiles/IWTSPlugin_h.h"

// Inherited via IWTSPlugin
// Called by the Remote Desktop Services subsystem (specifically, the Remote Desktop Session Host process) 
// when the plugin is loaded during a Remote Desktop session initialization.
// IWTSVirtualChannelManager is thus, passed to the plugin by the Remote Desktop Services subsystem.
IFACEMETHODIMP CToyPluginImpl::Initialize(IWTSVirtualChannelManager* pChannelMgr)
{
    Log(L"CToyPluginImpl::Initialize started");
    ComPtr<IUnknown> pUnknown;
    Log(L"QueryPluginServiceProvider", pChannelMgr->QueryInterface(IID_PPV_ARGS(&_pPluginServiceProvider)));
    Log(L"GetWindowInfoService", _pPluginServiceProvider->GetService(RDCLIENT_WINDOW_INFO_SERVICE, &pUnknown));
    Log(L"QueryWindowInfoService", pUnknown.As(&_pWindowInfoService));
    Log(L"GetWindowParentService", _pPluginServiceProvider->GetService(RDCLIENT_WINDOW_PARENT_SERVICE, &pUnknown));
    Log(L"QueryWindowParentService", pUnknown.As(&_pWindowParentService));

    unsigned char* pChannelName = (unsigned char*)"SamplePluginChannel";
    Log(L"Creating listener for channel SamplePluginChannel.");
    auto hr = pChannelMgr->CreateListener(pChannelName, 0, this, _pListener.ReleaseAndGetAddressOf());

    Log(L"CreateListener", hr);
    Log(L"CToyPluginImpl::Initialize ended");
    return hr;
}

IFACEMETHODIMP CToyPluginImpl::Connected(void)
{
    Log(L"CToyPluginImpl::Connected started");
    _compositor.Run(_pWindowParentService);
    Log(L"CToyPluginImpl::Connected ended");
    return S_OK;
}

IFACEMETHODIMP CToyPluginImpl::Disconnected(DWORD dwDisconnectCode)
{
    Log(L"CToyPluginImpl::Disconnected started");
    Log(L"CToyPluginImpl::Disconnected ended");
    return S_OK;
}

IFACEMETHODIMP CToyPluginImpl::Terminated(void)
{
    Log(L"CToyPluginImpl::Terminated started");
    // Reset() releases AND nulls each ComPtr so the destructor won't Release() them a second
    // time. Raw ->Release() left the smart pointers dangling, causing a double-release/crash
    // mid-destructor that prevented the WRL object count from reaching zero (process hung).
    _pListener.Reset();
    _pWindowInfoService.Reset();
    _pPluginServiceProvider.Reset();
    Log(L"CToyPluginImpl::Terminated ended");
    return S_OK;
}

// Inherited via IWTSListenerCallback
IFACEMETHODIMP CToyPluginImpl::OnNewChannelConnection(
    IWTSVirtualChannel* pChannel,
    BSTR data,
    BOOL* pbAccept,
    IWTSVirtualChannelCallback** ppCallback)
{
    Log(L"CToyPluginImpl::OnNewChannelConnection started");
    // Assuming the connection is accepted trivialy, since, this is a toy plugin.
    *pbAccept = true;

    // Create a callback instance which is called when channel gets some data.
    ComPtr<IWTSVirtualChannelCallback> pVirtualChannelCallback = 
        Make<CToyPluginVirtualChannelCallbackImpl>(pChannel, _pWindowInfoService);
    pVirtualChannelCallback.CopyTo(ppCallback);

    Log(L"CToyPluginImpl::OnNewChannelConnection ended");

    return S_OK;
}
