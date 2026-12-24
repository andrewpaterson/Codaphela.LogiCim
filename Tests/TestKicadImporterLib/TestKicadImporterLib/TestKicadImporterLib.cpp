#include "BaseLib/LeakDetector.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/TypeNames.h"
#include "BaseLib/TypeConverter.h"
#include "BaseLib/GlobalMemory.h"
#include "TestLib/Assert.h"
#include "TestLib/AssertStatistics.h"


void TestKicadSchemParser(void);
void TestKicadSchemImporter(void);
void TestKicadSchemFile(void);
void TestKicadSchemNetlist(void);
void TestKicadSchemLogicim(void);
void TestKicadSchemBoardFiles(void);
void TestKicadSchemDecode(void);
void TestKicadSchemPower(void);
void TestKicadSchemSwitches(void);
void TestKicadSchemFaults(void);
void TestKicadSchemPassives(void);
void TestKicadSymbolLibraries(void);


int __cdecl main(void)
{
	int iResult;

	BreakOnAllocation(0);
	InitTotalStatistics();

	TypesInit();
	TypeConverterInit();
	MemoryInit();

	TestKicadSchemParser();
	TestKicadSchemImporter();
	TestKicadSchemFile();
	TestKicadSymbolLibraries();
	TestKicadSchemNetlist();
	TestKicadSchemLogicim();
	TestKicadSchemBoardFiles();
	TestKicadSchemPassives();
	TestKicadSchemDecode();
	TestKicadSchemPower();
	TestKicadSchemSwitches();
	TestKicadSchemFaults();

	MemoryKill();
	TypeConverterKill();
	TypesKill();

	iResult = TestTotalStatistics();
	LeakDetection();
	return iResult;
}

