#include <iostream>
#include <string>
#include <vector>

// Windows settings for the local web server.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "libraries/httplib.h"
#include <windows.h>
#include <shellapi.h>
#pragma comment(lib, "shell32.lib")
using namespace std;

#include "src/DataStructures.h"
#include "src/FileHandling.h"
#include "src/System.h"
#include "src/Server.h"
#include "src/tests.cpp"

// START.cmd test sends --test. Normal startup runs the website.
int main(int argc, char *argv[])
{
    try
    {
        if (argc > 1 && string(argv[1]) == "--test")
            return runTests();
        serve();
        return 0;
    }
    catch (exception &e)
    {
        cerr << "EVORA stopped: " << e.what() << "\nCheck data/records.txt and port 8792.\n";
        return 1;
    }
}
