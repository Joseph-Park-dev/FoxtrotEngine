#pragma once
#ifdef WININPUT_EXPORTS
	#define WININPUT_API __declspec(dllexport)
#else
	#define WININPUT_API __declspec(dllimport)
#endif