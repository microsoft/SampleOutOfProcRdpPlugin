#include "pch.h"
#include <conio.h>
#include <thread>
#include <functional> // Include this header for bind
#include "Utils.h"

using namespace winrt;
using namespace Windows::Foundation;

using namespace std;

int main()
{
    cout << "Starting SampleApplication" << endl;
    int _;
    cout << "Initializing the COM apartment" << endl;
    winrt::init_apartment();
    _ = _getch();

    cout << "Opening channel named SamplePluginChannel" << endl;
    string channelName = "SamplePluginChannel";
    // string channelName = "rdpdr";

    HANDLE virtualChannelHandle = WTSVirtualChannelOpenEx(WTS_CURRENT_SESSION, channelName.data(), WTS_CHANNEL_OPTION_DYNAMIC);

    _ = _getch();

    if (virtualChannelHandle == NULL) {
        cerr << "Failed to open virtual channel. Error: " << GetLastError() << endl;
        _ = _getch();
        return 1;
    }
    cout << "Connected to virtual channel: " << channelName << endl;

    // Ask which demo to run. The choice decides the command sent to the plugin and how replies are read.
    cout << "Select one of the following:" << endl;
    cout << "  1. Add 2 numbers (the plugin on the client side adds them and sends back the sum)" << endl;
    cout << "  2. Ping pong (the plugin on the client side keeps sending echo 1, echo 2, ... until you stop it)" << endl;
    int selection = 0;
    cin >> selection;

    string payloadToSendToPlugin;
    bool readContinuously = false;
    if (selection == 1) {
        int firstNumber = 0;
        int secondNumber = 0;
        cout << "Now enter 2 numbers separated by a space. The plugin on the client side will add them and send back the sum:" << endl;
        cin >> firstNumber >> secondNumber;
        payloadToSendToPlugin = "ADD " + to_string(firstNumber) + " " + to_string(secondNumber);
    }
    else if (selection == 2) {
        payloadToSendToPlugin = "PINGPONG";
        readContinuously = true;
    }
    else {
        cerr << "Invalid selection. Please run the program again and enter 1 or 2." << endl;
        WTSVirtualChannelClose(virtualChannelHandle);
        _ = _getch();
        return 1;
    }

    cout << "Initialzing Utils" << endl;
    auto& utils = Utils::getInstance();
    _ = _getch();

    cout << "Sending message to the plugin" << endl;
    utils.WriteToVirtualChannel(virtualChannelHandle, payloadToSendToPlugin);
    _ = _getch();

    // Read data from the plugin in a different thread. Since, this is a new thread and uses APIs like 
    // WTSVirtualChannelRead, we should explicitly initialize the apartment.
    cout << "Reading data from the plugin" << endl;
    atomic<bool> stopReading{ false };
    thread readerThread([&utils, &stopReading, readContinuously](HANDLE hChannel) {
        winrt::init_apartment();
        utils.ReadFromVirtualChannel(hChannel, readContinuously, stopReading);
        }, virtualChannelHandle);

    if (readContinuously) {
        cout << "Press any key to stop the ping pong." << endl;
        _ = _getch();
        stopReading = true;
    }
    else {
        _ = _getch();
    }

    readerThread.join();

    // Closing the channel also tells the plugin (OnClose) to stop its echo loop.
    cout << "Closing the virtual channel" << endl;
    WTSVirtualChannelClose(virtualChannelHandle);
    _ = _getch();

    // To hold the console window to see the output.
    cout << "Press any key to stop the program." << endl;
    _ = _getch();

    return 0;
}
