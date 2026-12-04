// Runs a fuzz target on files without libFuzzer: for the replay of a corpus or of a crash on i386.
// Usage: replay_<target> FILE...
#include <stdint.h>
#include <stdio.h>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size);

int main(int argc, char** argv)
{
	for (int i = 1; i < argc; i++) {
		FILE* f = fopen(argv[i], "rb");
		if (!f) {
			perror(argv[i]);
			return 1;
		}
		std::vector<uint8_t> buf;
		int c;
		while ((c = fgetc(f)) != EOF)
			buf.push_back((uint8_t)c);
		fclose(f);
		LLVMFuzzerTestOneInput(buf.data(), buf.size());
	}
	printf("replayed %d inputs\n", argc - 1);
	return 0;
}
