#pragma once
#ifdef GENERICDATA_EXPORTS
	#define GENERICDATA_API __declspec(dllexport)
#else
	#define GENERICDATA_API __declspec(dllimport)
#endif