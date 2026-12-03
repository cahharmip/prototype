#pragma once

class DataReader;

// reads one section of a data file (or the whole file, for a file without sections) into whatever it fills
class ISectionReader
{
public:
	virtual ~ISectionReader() = default;
	virtual void Read(DataReader& section) = 0;
};
