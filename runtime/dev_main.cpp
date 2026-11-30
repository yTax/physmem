#include <windows.h>

extern int titan_dev_run();

int APIENTRY wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int)
{
	return titan_dev_run();
}
