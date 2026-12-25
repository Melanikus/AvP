// See hudson_nav_save.h. Written 2026-11-05 for the AvP port.
#include "hudson_nav_save.h"
#include "plain_write.h"   // a file is written only through PlainWrite_FOpen, never through a link (card 6, Tao 1)

#include <stdarg.h>
#include <string.h>

// Makes a file that is not open.
HudsonNavSaveFile::HudsonNavSaveFile() : file(0), bytes(0), most(0), why(0)
{
}

// Closes the file if it is still open.
HudsonNavSaveFile::~HudsonNavSaveFile()
{
	Close();
}

// Starts a new file at path, emptying any left by an earlier run, which will stop at mostBytes. False if it cannot be opened. Only plain files are written, never through a link.
bool HudsonNavSaveFile::Open(const char *path, long mostBytes)
{
	Close();

	bytes = 0;
	most = mostBytes;
	why = 0;
	file = PlainWrite_FOpen(path, "w");

	if (!file)
	{
		why = "the disk said no";
	}

	return file != 0;
}

// Adds a line, cut to kHudsonNavSaveMostLine characters. It stops being written at the size limit or at the first time the disk says no.
void HudsonNavSaveFile::Line(const char *format, ...)
{
	if (!file)
	{
		return;
	}

	char line[kHudsonNavSaveMostLine + 2];
	va_list arguments;

	va_start(arguments, format);

	int const written = vsnprintf(line, kHudsonNavSaveMostLine, format, arguments);

	va_end(arguments);

	// Nothing that goes in here is that long. If it ever is, what's kept is the start of it.
	int length = written < 0 ? 0 : written;

	if (length >= kHudsonNavSaveMostLine)
	{
		length = kHudsonNavSaveMostLine - 1;
	}

	line[length] = '\n';
	length++;

	if (bytes + length > most)
	{
		// the last thing in the file says it isn't all there
		fputs("# stopped here: the file reached its limit\n", file);
		why = "too big";
		fclose(file);
		file = 0;
		return;
	}

	if (fwrite(line, 1, (size_t)length, file) != (size_t)length)
	{
		why = "the disk said no";
		fclose(file);
		file = 0;
		return;
	}

	bytes += length;
}

// Puts what has been written on the disk, so that a run that dies part way still leaves it all up to here.
void HudsonNavSaveFile::Flush()
{
	if (file && fflush(file) != 0)
	{
		why = "the disk said no";
		fclose(file);
		file = 0;
	}
}

// Closes the file.
void HudsonNavSaveFile::Close()
{
	if (file)
	{
		if (fclose(file) != 0 && !why)
		{
			why = "the disk said no";
		}

		file = 0;
	}
}
