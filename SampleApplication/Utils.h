#pragma once
#include <atomic>

class Utils
{
public:

    static Utils& getInstance()
    {
        static Utils instance;
        return instance;
    }

    // Singleton so don't allow copy constructor or assignment operator
    Utils(const Utils&) = delete;
    Utils& operator=(const Utils&) = delete;

    // Reads one message and returns, or, when readContinuously is true, keeps reading until stopRequested is set.
    void ReadFromVirtualChannel(HANDLE hChannel, bool readContinuously, const std::atomic<bool>& stopRequested);
    void WriteToVirtualChannel(HANDLE hChannel, const std::string& message);

private:
    // Singleton so don't allow constructor or destructor
    Utils() = default;
    ~Utils() = default;
};

