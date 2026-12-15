# Installing the plugin as an MSIX package

To be able to generate and install the msix, do the following.
## Create a self signing certificate
This is an optional step as Visual Studio lets you create a test certificate. But if you want to use a custom certificate manually, follow the below steps.
1. $FriendlyName = "SamplePluginMsixCert"
2. $MyStore = "Cert:\CurrentUser\My"
3. $SelfSignCertPassword = "<YourPassword>"
4. $SecureStringPassword = (ConvertTo-SecureString $SelfSignCertPassword  -Force -AsPlainText)
5. $CertStoreLocation = "Cert:\LocalMachine\Root"
6. $CertFilePath = "C:\Users\<UserName>\Documents\$FriendlyName.pfx"
7. $Subject = 'CN=Microsoft Corporation, O=Microsoft Corporation, L=Redmond, S=Washington, C=US'
8. $MyCert = New-SelfSignedCertificate -FriendlyName $FriendlyName -CertStoreLocation $MyStore -Type CodeSigningCert -Subject $Subject
9. $RootStore = 'Cert:\LocalMachine\Root'
10. $RootCert = Get-Item -LiteralPath (Join-Path $RootStore $MyCert.Thumbprint) -ErrorAction SilentlyContinue
11. Export-PfxCertificate -Cert $MyCert -Password $SecureStringPassword -FilePath $CertFilePath -Force
12. Import-PfxCertificate -FilePath $CertFilePath -Password $SecureStringPassword -CertStoreLocation $CertStoreLocation
13. Test-Path -Path $CertFilePath

## Copy the proxy/stub dll into this project
The package includes `SamplePluginProxyStub.dll` (see `<Content Include="SamplePluginProxyStub.dll" />` in `SamplePluginMsix.wapproj`). 
It is not checked in (`*.dll` is git ignored), so after building `IWTSPluginProxy` copy it here:
```
copy x64\Release\IWTSPluginProxy.dll SamplePluginMsix\SamplePluginProxyStub.dll
```

## Sign the msix using the above certificate
Right click on `SamplePluginMsix` project -> Publish -> Create App Packages... In the prompt select the `.pfx` that was created above or create one now using Visual Studio. This generates the `msix`.

From the command line (Developer PowerShell), a signed sideload package can be built with:
```
msbuild SamplePluginMsix\SamplePluginMsix.wapproj /restore /p:Configuration=Release /p:Platform=x64 /p:AppxBundle=Never /p:UapAppxPackageBuildMode=SideloadOnly /p:AppxPackageSigningEnabled=true /p:PackageCertificateKeyFile= /p:PackageCertificateThumbprint=<YourCertificateThumbprint>
```
The package is written to `SamplePluginMsix\AppPackages\SamplePluginMsix_<Version>_x64_Test\`.

## Install the msix now.
If the signing certificate is not trusted on the machine yet, import it first (from an administrator PowerShell):
```
Import-Certificate -FilePath .\SamplePluginMsix_<Version>_x64.cer -CertStoreLocation Cert:\LocalMachine\TrustedPeople
Add-AppxPackage .\SamplePluginMsix_<Version>_x64.msix
```

# Publishing to the Microsoft Store
The manifest uses the Store identity `MicrosoftCorporationII.fb3b91ad-b5a6-40ec-a2a1-d09`, so the same project builds the Store package.
1. Increase `Version` in the `<Identity>` element of `Package.appxmanifest`. It must be higher than every version already published in Partner Center.
2. Build the Store upload (no signing needed, the Store signs the package):
   ```
   msbuild SamplePluginMsix\SamplePluginMsix.wapproj /restore /p:Configuration=Release /p:Platform=x64 /p:UapAppxPackageBuildMode=StoreUpload /p:AppxBundle=Never /p:AppxPackageSigningEnabled=false /p:AppxPackageDir=<OutputFolder>\
   ```
   This produces `SamplePluginMsix_<Version>_x64.msixupload` in `<OutputFolder>`.
3. In Partner Center, create a new submission for the app, upload the `.msixupload` under Packages and submit it for certification.
   The package uses the restricted capability `runFullTrust`, which needs a justification in the submission.

# FAQs
## What makes this msix COM capable?
In the manifest we have
```
<com:Extension Category="windows.comServer">
    <com:ComServer>
        <com:ExeServer Executable="SamplePlugin\SamplePlugin.exe">
            <com:Class Id="7B426A55-B731-482B-9D35-CF2A810712CB"></com:Class>
        </com:ExeServer>
    </com:ComServer>
</com:Extension>
```
1. `<com:Extension Category="windows.comServer">`:	Declares a COM Server in the MSIX package.
2. `<com:ExeServer Executable="SamplePlugin\SamplePlugin.exe">`: Defines the COM server binary (must be inside the package). `SamplePlugin.exe` must implement COM properly. Basically when the COM server is launched this exe will be executed.
3. `<com:Class Id="7B426A55-B731-482B-9D35-CF2A810712CB">`: Registers a specific COM class (CLSID) for this server.

Following happens because of this,
1. When the MSIX package is installed, Windows registers the COM server.
2. If an external app requests the COM class (CLSID: 7B426A55-B731-482B-9D35-CF2A810712CB), Windows launches `SamplePlugin.exe` as the COM server.

So, the flow then becomes, 
1. MSIX launches the exe `SamplePlugin.exe`
2. the exe loads the COM class with CLSID 7B426A55-B731-482B-9D35-CF2A810712CB

## How to extend the capabilities of our plugin by integrating a custom plugin as an App Extension which is COM capable?
```
<uap3:Extension Category="windows.appExtension">
    <uap3:AppExtension 
        Name="com.microsoft.rdp.plugin.wtsplugin"
        Id="ToyPlugin"
        DisplayName="Toy Plugin"
        Description="Toy plugin for the UWP app."
        PublicFolder="Public">
        <uap3:Properties>
            <ComServer>7B426A55-B731-482B-9D35-CF2A810712CB</ComServer>
        </uap3:Properties>
    </uap3:AppExtension>
</uap3:Extension>
```
1. `<uap3:Extension>`: Extends the functionality of an app by defining custom extensions that integrate with the Windows ecosystem. 
2. `windows.appExtension`: Category allows apps to expose plugins or extensibility points that other apps or the system can use.
3. `com.microsoft.rdp.plugin.wtsplugin`: The unique identifier for the extension.
4. `Id="ToyPlugin"`: A unique ID for this extension within the app package.
5. `PublicFolder="Public"`: Specifies a folder inside the MSIX package that contains public resources (like configs, binaries, or assets).
6. `<ComServer>7B426A55-B731-482B-9D35-CF2A810712CB</ComServer>`: This links the extension to a COM Server, which handles the plugin’s execution.
7. `<InitializationDvcName>SamplePluginChannel</InitializationDvcName>`: The dynamic virtual channel name this plugin serves. When the remote side opens a channel with this name, an RDP client that loads plugins on demand (for example Windows App) uses it to find and activate this plugin. Without it the plugin is never launched for `SamplePluginChannel`.

## How is the plugin is discovered and used?
1. Windows installs the MSIX package.
2️. The extension gets registered in the system.
3️. Other applications or system components query for available extensions using the AppExtension API.
4️. If a match is found (e.g., an RDP client looks for com.microsoft.rdp.plugin.wtsplugin), Windows loads the extension dynamically.

## How is the SamplePluginProxyStub used to do marshalling and unmarshalling?
1. The `SamplePluginProxyStub.dll` (built by the `IWTSPluginProxy` project as `IWTSPluginProxy.dll` and copied here) has COM classes which enable marshalling and unmarshalling. The CLSID of that COM class is `A9FA1CF7-3024-433B-86A7-950621770265` (`CLSID_IWTSPluginProxy` / `CLSID_SamplePluginProxyStub`) which comes from the `IWTSPlugin.idl` file.
2. In the `Package.appxmanifest` look for the `com:ComInterface` section which tells which COM interfaces will use the `SamplePluginProxyStub.dll` for marshalling and unmarshalling. For example, 
   `<com:ProxyStub Id="A9FA1CF7-3024-433B-86A7-950621770265" DisplayName="SamplePluginProxyStub" Path="SamplePluginProxyStub.dll" />` says that register a proxy stub with IID `A9FA1CF7-3024-433B-86A7-950621770265` and when its invoked for marshalling and unmarshalling use the `SamplePluginProxyStub.dll`.
   `<com:Interface Id="C0C62619-3BC1-4095-9B9A-84503E37DAA5" ProxyStubClsid="A9FA1CF7-3024-433B-86A7-950621770265" />` tells that use the aformentioned proxy stub when marshalling unmarshalling communication involving COM Interface with IID `C0C62619-3BC1-4095-9B9A-84503E37DAA5`

