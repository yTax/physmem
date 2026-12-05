// Manual smoke test for the approval-page launch path. It opens the URL in
// the default browser's private window and prints whether the launch was
// accepted; run it from a normal (non-elevated) shell.
#include <cstdio>

#include "loader_flow.h"

int main(int argc, char** argv)
{
	const char* url = argc > 1 ? argv[1] : "https://example.com/";
	const bool opened = host::OpenApprovalUrl(url);
	std::printf("open=%d\n", opened ? 1 : 0);
	return opened ? 0 : 1;
}
