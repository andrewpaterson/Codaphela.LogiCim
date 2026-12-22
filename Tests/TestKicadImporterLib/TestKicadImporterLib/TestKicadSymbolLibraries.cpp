#include "BaseLib/LogToMemory.h"
#include "BaseLib/FileUtil.h"
#include "KicadLib/KicadPathVariables.h"
#include "KicadLib/KicadSymbolLibraries.h"
#include "TestLib/Assert.h"


#define KICAD_TEST_LIBRARY_TABLE		"Input" _FS_ "Kicad" _FS_ "sym-lib-table"
#define KICAD_TEST_PROJECT_SCHEMATIC	"Input" _FS_ "Kicad" _FS_ "Library" _FS_ "Project" _FS_ "Project.kicad_sch"
#define KICAD_TEST_OTHER_SCHEMATIC		"Input" _FS_ "Kicad" _FS_ "Computer" _FS_ "Audio" _FS_ "Audio Clock" _FS_ "Audio Clock.kicad_sch"
#define KICAD_TEST_CLOCK_SCHEMATIC		"${_658_COMPUTER_}/Kicad/Computer/Audio/Audio Clock/Audio Clock.kicad_sch"


//////////////////////////////////////////////////////////////////////////
//
// The variables with ${_658_COMPUTER_} as the test's Input directory, in
// full: a library's path that isn't absolute is from its table's
// directory.
//
//////////////////////////////////////////////////////////////////////////
static void InitKicadTestVariables(CKicadPathVariables* pcVariables)
{
	CChars		szInput;
	CFileUtil	cFileUtil;

	szInput.Init("Input");
	cFileUtil.FullPath(&szInput);
	pcVariables->Init();
	pcVariables->Set("_658_COMPUTER_", szInput.Text());
	szInput.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void AssertKicadSymbolNotFound(EKicadSymbolLibraryFound eExpected, CKicadSymbolLibraries* pcLibraries, const char* szLibraryId, const char* szDrawnIn)
{
	EKicadSymbolLibraryFound	eFound;

	eFound = KSLF_Found;
	AssertNull(pcLibraries->GetSymbol(szLibraryId, szDrawnIn, &eFound));
	AssertInt(eExpected, eFound);
}


//////////////////////////////////////////////////////////////////////////
//
// A library found by its name in the global table, read once.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSymbolLibrariesGlobalTable(void)
{
	CKicadPathVariables			cVariables;
	CKicadSymbolLibraries		cLibraries;
	CKicadSchemLibSymbol*		pcSymbol;
	EKicadSymbolLibraryFound	eFound;

	InitKicadTestVariables(&cVariables);
	cLibraries.Init(&cVariables);

	//With no table no library is found.
	AssertString("", cLibraries.GetGlobalTable());
	AssertKicadSymbolNotFound(KSLF_NotInTable, &cLibraries, "HCP65:Audio_Clock", NULL);
	AssertFalse(cLibraries.LoadGlobalTable("Input" _FS_ "Kicad" _FS_ "Symbols" _FS_ "sym-lib-table"));
	AssertString("", cLibraries.GetGlobalTable());
	AssertKicadSymbolNotFound(KSLF_NotInTable, &cLibraries, "HCP65:Audio_Clock", NULL);

	//The entries in KiCad's own format that aren't disabled.
	AssertTrue(cLibraries.LoadGlobalTable(KICAD_TEST_LIBRARY_TABLE));
	AssertTrue(StrEmpty(cLibraries.GetGlobalTable()) == false);
	AssertSize(5, cLibraries.NumEntries());
	AssertSize(0, cLibraries.NumLibrariesRead());

	eFound = KSLF_NoSymbol;
	pcSymbol = cLibraries.GetSymbol("HCP65:Audio_Clock", NULL, &eFound);
	AssertNotNull(pcSymbol);
	AssertInt(KSLF_Found, eFound);
	AssertString("Audio_Clock", pcSymbol->GetName());
	AssertString(KICAD_TEST_CLOCK_SCHEMATIC, pcSymbol->GetProperties()->GetValue("Schematic"));
	AssertSize(32, pcSymbol->NumPins());
	AssertSize(1, cLibraries.NumLibrariesRead());

	//The library is read once, and why a symbol wasn't found needn't be asked.
	pcSymbol = cLibraries.GetSymbol("HCP65:Selector_12bit", KICAD_TEST_OTHER_SCHEMATIC, NULL);
	AssertNotNull(pcSymbol);
	AssertString("Selector_12bit", pcSymbol->GetName());
	AssertNull(cLibraries.GetSymbol("HCP65:Selector_13bit", NULL, NULL));
	AssertSize(1, cLibraries.NumLibrariesRead());

	//A path from the table's directory is the same file.
	pcSymbol = cLibraries.GetSymbol("Relative:Audio_Clock", NULL, &eFound);
	AssertNotNull(pcSymbol);
	AssertPointer(cLibraries.GetSymbol("HCP65:Audio_Clock", NULL, NULL), pcSymbol);
	AssertSize(1, cLibraries.NumLibrariesRead());

	AssertKicadSymbolNotFound(KSLF_NoSymbol, &cLibraries, "HCP65:Selector_13bit", NULL);
	AssertKicadSymbolNotFound(KSLF_NoSymbol, &cLibraries, "HCP65:HCP65:Audio_Clock", NULL);
	AssertKicadSymbolNotFound(KSLF_NoLibraryName, &cLibraries, "Audio_Clock", NULL);
	AssertKicadSymbolNotFound(KSLF_NoLibraryName, &cLibraries, ":Audio_Clock", NULL);
	AssertKicadSymbolNotFound(KSLF_NoLibraryName, &cLibraries, NULL, NULL);
	AssertKicadSymbolNotFound(KSLF_NotInTable, &cLibraries, "Nothing:Audio_Clock", NULL);
	AssertKicadSymbolNotFound(KSLF_NotInTable, &cLibraries, "Old:Audio_Clock", NULL);
	AssertKicadSymbolNotFound(KSLF_NotInTable, &cLibraries, "Off:Audio_Clock", NULL);

	cLibraries.Kill();
	cVariables.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The libraries that can't be read: a file that's gone, a path whose
// variable isn't set, and a file that isn't a library.  Each is asked for
// once.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSymbolLibrariesNotRead(void)
{
	CKicadPathVariables		cVariables;
	CKicadSymbolLibraries	cLibraries;
	CLogToMemory			cMemoryLog;
	char					szLogText[1024];

	InitKicadTestVariables(&cVariables);
	cLibraries.Init(&cVariables);
	AssertTrue(cLibraries.LoadGlobalTable(KICAD_TEST_LIBRARY_TABLE));

	AssertKicadSymbolNotFound(KSLF_NoFile, &cLibraries, "Gone:R", NULL);
	AssertSize(1, cLibraries.NumLibrariesRead());
	AssertKicadSymbolNotFound(KSLF_NoFile, &cLibraries, "Gone:C", NULL);
	AssertSize(1, cLibraries.NumLibrariesRead());

	//KiCad's own libraries are at a variable only KiCad knows: passed over, with nothing logged.
	cMemoryLog.Start(true);
	AssertKicadSymbolNotFound(KSLF_PathNotSet, &cLibraries, "Device:R", NULL);
	cMemoryLog.Stop(szLogText, 1024);
	AssertString("", szLogText);
	AssertSize(1, cLibraries.NumLibrariesRead());

	cVariables.Set("KICAD_TEST_SYMBOL_DIR", "Input" _FS_ "Kicad" _FS_ "Symbols");
	AssertKicadSymbolNotFound(KSLF_NoFile, &cLibraries, "Device:R", NULL);
	AssertSize(2, cLibraries.NumLibrariesRead());

	cMemoryLog.Start(true);
	AssertKicadSymbolNotFound(KSLF_NotRead, &cLibraries, "Schematic:R", NULL);
	cMemoryLog.Stop(szLogText, 1024);
	AssertTrue(strstr(szLogText, "Audio Clock.kicad_sch] isn't a KiCad symbol library.") != NULL);
	AssertSize(3, cLibraries.NumLibrariesRead());

	cMemoryLog.Start(true);
	AssertKicadSymbolNotFound(KSLF_NotRead, &cLibraries, "Schematic:R", NULL);
	cMemoryLog.Stop(szLogText, 1024);
	AssertString("", szLogText);
	AssertSize(3, cLibraries.NumLibrariesRead());

	cLibraries.Kill();
	cVariables.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The table beside the schematic a symbol is drawn in comes before the
// global one, and ${KIPRJMOD} in it is its directory.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSymbolLibrariesProjectTable(void)
{
	CKicadPathVariables		cVariables;
	CKicadSymbolLibraries	cLibraries;
	CKicadSchemLibSymbol*	pcSymbol;
	CKicadSchemLibSymbol*	pcGlobal;

	InitKicadTestVariables(&cVariables);
	cLibraries.Init(&cVariables);

	//With no global table, the project's alone.
	pcSymbol = cLibraries.GetSymbol("HCP65:Audio_Clock", KICAD_TEST_PROJECT_SCHEMATIC, NULL);
	AssertNotNull(pcSymbol);
	AssertString("Project Clock.kicad_sch", pcSymbol->GetProperties()->GetValue("Schematic"));
	AssertSize(1, pcSymbol->NumPins());
	AssertSize(1, cLibraries.NumEntries());
	AssertKicadSymbolNotFound(KSLF_NotInTable, &cLibraries, "HCP65:Audio_Clock", KICAD_TEST_OTHER_SCHEMATIC);
	AssertKicadSymbolNotFound(KSLF_NotInTable, &cLibraries, "HCP65:Audio_Clock", NULL);

	AssertTrue(cLibraries.LoadGlobalTable(KICAD_TEST_LIBRARY_TABLE));
	AssertSize(6, cLibraries.NumEntries());

	//A schematic in a directory with no table, and one with no directory, have the global table's.
	pcGlobal = cLibraries.GetSymbol("HCP65:Audio_Clock", KICAD_TEST_OTHER_SCHEMATIC, NULL);
	AssertNotNull(pcGlobal);
	AssertSize(32, pcGlobal->NumPins());
	AssertPointer(pcGlobal, cLibraries.GetSymbol("HCP65:Audio_Clock", NULL, NULL));
	AssertPointer(pcGlobal, cLibraries.GetSymbol("HCP65:Audio_Clock", "Audio Clock.kicad_sch", NULL));

	//The project's library is the project's, whatever the global one has; its other libraries are the global table's.
	AssertPointer(pcSymbol, cLibraries.GetSymbol("HCP65:Audio_Clock", KICAD_TEST_PROJECT_SCHEMATIC, NULL));
	AssertKicadSymbolNotFound(KSLF_NoSymbol, &cLibraries, "HCP65:Selector_12bit", KICAD_TEST_PROJECT_SCHEMATIC);
	AssertPointer(pcGlobal, cLibraries.GetSymbol("Relative:Audio_Clock", KICAD_TEST_PROJECT_SCHEMATIC, NULL));
	AssertKicadSymbolNotFound(KSLF_NoFile, &cLibraries, "Gone:R", KICAD_TEST_PROJECT_SCHEMATIC);
	AssertSize(6, cLibraries.NumEntries());
	AssertSize(3, cLibraries.NumLibrariesRead());

	cLibraries.Kill();
	cVariables.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSymbolLibrariesReadTable(void)
{
	CKicadPathVariables		cVariables;
	CKicadSymbolLibraries	cLibraries;
	CLogToMemory			cMemoryLog;
	char					szLogText[1024];
	char					szTable[] = "(sym_lib_table (version 7)\n"
		"	(lib (name \"A\")(type \"KiCad\")(uri \"A.kicad_sym\")(options \"\")(descr \"\"))\n"
		"	(lib (name \"A\")(type \"KiCad\")(uri \"Again.kicad_sym\"))\n"
		"	(lib (name \"B\")(type \"KiCad\")(uri \"\"))\n"
		"	(lib (name \"\")(type \"KiCad\")(uri \"C.kicad_sym\"))\n"
		"	(lib (name \"D\")(uri \"D.kicad_sym\"))\n"
		"	(lib (name \"E\")(type \"KiCad\")(uri \"E.kicad_sym\")(hidden))\n"
		"	(fp_lib (name \"F\")(type \"KiCad\")(uri \"F.kicad_sym\")))\n";
	char					szFootprints[] = "(fp_lib_table (version 7) (lib (name \"A\")(type \"KiCad\")(uri \"A.pretty\")))";
	char					szBroken[] = "(sym_lib_table (version 7) (lib (name \"A\")";

	cVariables.Init();
	cLibraries.Init(&cVariables);

	//A library's first entry is the one; an entry without a name, a path or a type isn't one; a hidden library is still one.
	AssertTrue(cLibraries.ReadTable(szTable, "Table"));
	AssertSize(2, cLibraries.NumEntries());

	cMemoryLog.Start(true);
	AssertFalse(cLibraries.ReadTable(szFootprints, "Footprints"));
	AssertFalse(cLibraries.ReadTable(szBroken, "Broken"));
	cMemoryLog.Stop(szLogText, 1024);
	AssertTrue(strstr(szLogText, "[Footprints] isn't a KiCad symbol library table.") != NULL);
	AssertTrue(strstr(szLogText, "[Broken] isn't a KiCad symbol library table.") != NULL);
	AssertSize(2, cLibraries.NumEntries());

	cLibraries.Kill();
	cVariables.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSymbolLibrariesPathVariables(void)
{
	CKicadPathVariables	cVariables;

	cVariables.Init();
	cVariables.Set("KICAD_TEST_A", "A");
	AssertTrue(cVariables.HasVariables("Symbols/HCP65.kicad_sym"));
	AssertTrue(cVariables.HasVariables(""));
	AssertTrue(cVariables.HasVariables("${KICAD_TEST_A}/HCP65.kicad_sym"));
	AssertTrue(cVariables.HasVariables("${KICAD_TEST_A}/${KICAD_TEST_A}"));
	AssertFalse(cVariables.HasVariables("${KICAD_TEST_NOT_SET}/HCP65.kicad_sym"));
	AssertFalse(cVariables.HasVariables("${KICAD_TEST_A}/${KICAD_TEST_NOT_SET}"));
	AssertFalse(cVariables.HasVariables("${KICAD_TEST_A"));
	cVariables.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSymbolLibraries(void)
{
	BeginTests();

	TestKicadSymbolLibrariesGlobalTable();
	TestKicadSymbolLibrariesNotRead();
	TestKicadSymbolLibrariesProjectTable();
	TestKicadSymbolLibrariesReadTable();
	TestKicadSymbolLibrariesPathVariables();

	TestStatistics();
}

