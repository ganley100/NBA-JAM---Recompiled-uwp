// uwp_main.cpp - entry point of the Xbox One (Dev Mode) / Windows UWP build.
// Compiled as C++/CX (/ZW): SDL_WinRTRunApp creates the CoreApplication view and then calls
// nbajam_main (main.cpp) on the app's main thread.
#include <SDL.h>
#include <SDL_main.h>
#include <windows.h>

#if !defined(__cplusplus_winrt)
#error uwp_main.cpp must be compiled with /ZW
#endif

#ifdef _MSC_VER
#pragma warning(disable : 4447)
#endif
#pragma comment(lib, "runtimeobject.lib")

extern "C" int nbajam_main(int argc, char **argv);

int CALLBACK WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
	return SDL_WinRTRunApp(nbajam_main, nullptr);
}
