#pragma once

class DataReader;

class ISectionReader
{
public:
	virtual ~ISectionReader() = default;
	virtual void Read(DataReader& section) = 0;
};
