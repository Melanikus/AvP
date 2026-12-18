// The test for the Bink film decoder's own most (BK-P24 in dependencies/libbinkdec/src/FileStream.cpp). Written 2026-12-18 for the AvP
// port (Windows x64, AvP #471). avpx/engine/files/input_file_size.h says why the game reads no file of more than 2147483647 bytes; the decoder opens its
// file itself, with a standard stream, so it holds itself to the same most.
//
// WHAT IT TESTS. On real files of 2147483647 bytes, 2147483648 bytes, and 4 GB and 100 bytes (sparse: input_file_size_files.h), the
// decoder's FileStream::Open reads the first, and its size is all of it, and leaves the other two closed.
//
// HOW IT RUNS. tests/build.ps1 compiles this with the decoder's FileStream.cpp (tests/bink_file_size_test.args). Its three files are made
// in the folder it runs in, and taken away at its end.
//
// RED FIRST: with the decoder's FileStream.cpp as it was before BK-P24, the two files too big are opened, and their checks fail.

#include "FileStream.h"   // the decoder's own: bink_file_size_test.args names only its folder
#include "input_file_size_files.h"

int main()
{
	printf("the Bink decoder's FileStream::Open reads a file of the most bytes, and not one more\n");
	BigFiles const files = MakeBigFiles("bink_file_size_test");

	{
		BinkCommon::FileStream stream;
		bool const opened = files.made && stream.Open(files.most);
		Check(opened, "a file of 2147483647 bytes is opened");
		Check(opened && stream.GetFileSize() == 2147483647u && stream.GetPosition() == 0, "its size is all of it, and it is read from its start");
		stream.Close();
	}

	{
		BinkCommon::FileStream stream;
		Check(files.made && !stream.Open(files.oneTooMany) && !stream.Is_Open(), "a file of 2147483648 bytes isn't, and is left closed");
	}

	{
		BinkCommon::FileStream stream;
		Check(files.made && !stream.Open(files.fourGigabytes) && !stream.Is_Open(), "nor one of 4 GB and 100 bytes");
	}

	RemoveBigFiles(files);
	return EndOfTest();
}
