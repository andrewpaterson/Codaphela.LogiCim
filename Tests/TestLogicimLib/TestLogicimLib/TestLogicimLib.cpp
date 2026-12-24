#include "BaseLib/LeakDetector.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/TypeNames.h"
#include "BaseLib/TypeConverter.h"
#include "BaseLib/GlobalMemory.h"
#include "StandardLib/Unknowns.h"
#include "TestLib/Assert.h"
#include "TestLib/AssertStatistics.h"


void TestGateViews(void);
void TestCircuitFile(void);
void TestSimulationState(void);
void TestTextViews(void);
void TestComponentSprites(void);
void TestCircuitGrid(void);
void TestWiring(void);
void TestTraceAutoConnector(void);
void TestLogic74Views(void);
void TestMemoryView(void);
void TestChipBlockView(void);
void TestViewPaths(void);
void TestSubcircuits(void);
void TestCircuitEditor(void);
void TestIncludedFiles(void);
void TestCircuitPowerUps(void);
void TestCircuitTests(void);
void TestPlugs(void);


int __cdecl main(void)
{
	int iResult;

	BreakOnAllocation(0);
	InitTotalStatistics();

	TypesInit();
	TypeConverterInit();
	MemoryInit();

	TestGateViews();
	TestCircuitFile();
	TestSimulationState();
	TestTextViews();
	TestComponentSprites();
	TestCircuitGrid();
	TestWiring();
	TestTraceAutoConnector();
	TestLogic74Views();
	TestMemoryView();
	TestChipBlockView();
	TestViewPaths();
	TestSubcircuits();
	TestCircuitEditor();
	TestIncludedFiles();
	TestCircuitTests();
	TestCircuitPowerUps();
	TestPlugs();

	MemoryKill();
	TypeConverterKill();
	TypesKill();

	iResult = TestTotalStatistics();
	LeakDetection();
	return iResult;
}

