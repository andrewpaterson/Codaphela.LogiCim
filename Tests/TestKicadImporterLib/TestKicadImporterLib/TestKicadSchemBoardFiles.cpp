#include "BaseLib/ArrayRecords.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/Logger.h"
#include "BaseLib/GlobalDataTypesIO.h"
#include "BaseLib/DataMemory.h"
#include "BaseLib/Chars.h"
#include "BaseLib/ArrayInt.h"
#include "BaseLib/NativeThread.h"
#include "BaseLib/UnionFind.h"
#include "StandardLib/Objects.h"
#include "MicroprocessorLib/Pin.h"
#include "MicroprocessorLib/Voltage.h"
#include "BaseLib/TextFile.h"
#include "LogicimLib/CircuitFile.h"
#include "LogicimLib/CircuitEditor.h"
#include "LogicimLib/CircuitTestRun.h"
#include "LogicimLib/InstancePath.h"
#include "LogicimLib/SubcircuitInstanceView.h"
#include "KicadLib/KicadPathVariables.h"
#include "KicadImporterLib/KicadSchemBoards.h"
#include "KicadImporterLib/KicadSchemBoardFiles.h"
#include "KicadImporterLib/KicadSchemFaultFinder.h"
#include "TestKicadSchemMaker.h"
#include "TestLib/Assert.h"
#include "TestLib/AssertFile.h"
#include "TestKicadSchemBoard.h"


#define BOARD_FILES			"Output" _FS_ "Boards"
#define BOARD_FILES_KICAD	BOARD_FILES _FS_ "Kicad"
#define BOARD_FILES_LOGICIM	BOARD_FILES _FS_ "LogiCim"

//KICAD_SCHEM_IMPORTER_VERSION and what importing the test schematics made with it (Input/Logicim).
#define IMPORTED_HASH		0xB7937716ED91B6CAULL


//Circuits and an importer of them, with files.
struct SBoardFilesTest
{
	Ptr<CCircuitFonts>					pFonts;
	CFamilyVoltageConfigurationStore	cFamilies;
	CKicadPathVariables					cVariables;
	CCircuitViews						cCircuits;
	CKicadSchemBoardImporter			cImporter;

	void Init(void)
	{
		CFileUtil	cFileUtil;

		ObjectsInit();
		pFonts = LoadCircuitFonts(KICAD_SCHEM_TEST_BOARD_FONTS, CCO_Unknown);
		ORoot()->Add(pFonts);
		cFamilies.Init();
		AssertTrue(cFamilies.Load(KICAD_SCHEM_TEST_BOARD_FAMILIES));
		InitKicadSchemTestVariables(&cVariables);
		cFileUtil.RemoveDir(BOARD_FILES);
		Begin();
	}

	void Kill(void)
	{
		End();
		cVariables.Kill();
		cFamilies.Kill();
		pFonts = NULL;
		ObjectsFlush();
		ObjectsKill(false);
	}

	void Begin(void)
	{
		cCircuits.Init();
		cImporter.Init(&cCircuits, &pFonts, &cVariables);
		cImporter.SetFiles();
	}

	void End(void)
	{
		cImporter.Kill();
		cCircuits.Kill();
	}

	void Restart(void)
	{
		End();
		Begin();
	}
};


//////////////////////////////////////////////////////////////////////////
//
// A path in the test's folder of boards, in full, into pszDest.
//
//////////////////////////////////////////////////////////////////////////
static const char* GetBoardFilesPath(CChars* pszDest, const char* szPath)
{
	pszDest->Kill();
	GetFullPath(pszDest, szPath);
	return pszDest->Text();
}


//////////////////////////////////////////////////////////////////////////
//
// Copies the schematic, with szNew in place of szOld in it if they're given,
// making the copy's folder.
//
//////////////////////////////////////////////////////////////////////////
static void CopyTestSchematic(const char* szFrom, const char* szTo, const char* szOld = NULL, const char* szNew = NULL)
{
	CFileUtil	cFileUtil;
	CChars		szText;
	CTextFile	cFile;
	void*		pvText;
	size		uiSize;

	pvText = cFileUtil.ReadAll(szFrom, &uiSize);
	AssertNotNull(pvText);
	szText.Init();
	szText.AppendSubString((char*)pvText, 0, uiSize);
	free(pvText);
	if (szOld != NULL)
	{
		AssertTrue(szText.Contains(szOld));
		szText.Replace(szOld, szNew);
	}
	cFileUtil.TouchDir(szTo, true);
	cFile.Init(szText.Text());
	AssertTrue(cFile.Write(szTo));
	cFile.Kill();
	szText.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Output/Boards/Kicad/Main: a board with two of the board
// Output/Boards/Kicad/Reset, "Power and Reset", drawn on it.
//
//////////////////////////////////////////////////////////////////////////
static void MakeTestBoards(void)
{
	CopyTestSchematic("Input" _FS_ "Kicad" _FS_ "Library" _FS_ "Two Headers" _FS_ "Two Headers.kicad_sch", BOARD_FILES_KICAD _FS_ "Main" _FS_ "Main.kicad_sch", "${_658_COMPUTER_}/", "../Reset/");
	CopyTestSchematic("Input" _FS_ "Power and Reset.kicad_sch", BOARD_FILES_KICAD _FS_ "Reset" _FS_ "Power and Reset.kicad_sch");
}


//////////////////////////////////////////////////////////////////////////
//
// Imports the schematic and writes the files it was converted to, as saving
// the project does.
//
//////////////////////////////////////////////////////////////////////////
static void ImportTestBoard(SBoardFilesTest* psTest, const char* szSchematic, const char* szFile)
{
	CCircuitView*			pcTop;
	CArrayProjectFilePtr	apsFiles;
	size					i;
	CFileUtil				cFileUtil;
	CChars					szPath;

	szPath.Init();
	pcTop = psTest->cImporter.Import(GetBoardFilesPath(&szPath, szSchematic));
	szPath.Kill();
	AssertNotNull(pcTop);
	apsFiles.Init();
	psTest->cImporter.GetConvertedFiles(&apsFiles);
	for (i = 0; i < apsFiles.NumElements(); i++)
	{
		if (!apsFiles.GetPtr(i)->IsOwn())
		{
			AssertTrue(SaveProjectFile(&psTest->cCircuits, apsFiles.GetPtr(i)));
		}
	}
	apsFiles.Kill();
	cFileUtil.TouchDir(szFile, true);
	AssertTrue(SaveCircuitsFile(&psTest->cCircuits, pcTop, NULL, szFile));
}


//////////////////////////////////////////////////////////////////////////
//
// Where a schematic's LogiCim file is, and a LogiCim file's schematic: the
// same place under the last Kicad or LogiCim folder.
//
//////////////////////////////////////////////////////////////////////////
static void TestBoardFilePaths(void)
{
	CChars	szPath;

	szPath.Init();
	AssertTrue(GetKicadSchemBoardFile("/A/HCP65/Kicad/Computer/Audio/Audio Clock/Audio Clock.kicad_sch", &szPath));
	AssertString("/A/HCP65/LogiCim/Computer/Audio/Audio Clock/Audio Clock.xml", szPath.Text());
	szPath.Clear();
	AssertTrue(GetKicadSchemBoardFile("C:\\Kicad\\HCP65\\Kicad\\Main.kicad_sch", &szPath));
	AssertString("C:/Kicad/HCP65/LogiCim/Main.xml", szPath.Text());
	szPath.Clear();
	AssertFalse(GetKicadSchemBoardFile("/A/Kicads/Main.kicad_sch", &szPath));
	AssertString("", szPath.Text());
	AssertFalse(GetKicadSchemBoardFile("/A/Kicad/Main.sch", &szPath));
	AssertString("", szPath.Text());
	AssertTrue(GetBoardFileKicadSchem("/A/HCP65/LogiCim/Main/Main.xml", &szPath));
	AssertString("/A/HCP65/Kicad/Main/Main.kicad_sch", szPath.Text());
	szPath.Clear();
	AssertFalse(GetBoardFileKicadSchem("/A/HCP65/Main.xml", &szPath));
	szPath.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Each board is converted to its own file, which knows the schematic it came
// from, its connectors and the symbols its parts came from.
//
//////////////////////////////////////////////////////////////////////////
static void TestBoardFilesConverted(void)
{
	SBoardFilesTest				sTest;
	CCircuitView*				pcTop;
	CCircuitView*				pcReset;
	SProjectFile*				psFile;
	CSubcircuitInstanceView*	pcInstance;
	CChars						szPath;
	CFileUtil					cFileUtil;
	size						i;
	size						uiInstances;
	CPinView*					pcPin;

	sTest.Init();
	MakeTestBoards();
	szPath.Init();
	pcTop = sTest.cImporter.Import(GetBoardFilesPath(&szPath, BOARD_FILES_KICAD _FS_ "Main" _FS_ "Main.kicad_sch"));
	AssertNotNull(pcTop);
	AssertSize(0, sTest.cImporter.NumFaults());
	AssertSize(2, sTest.cCircuits.NumFiles());
	AssertTrue(pcTop->GetFile()->IsOwn());
	AssertString("Main", pcTop->GetKey());
	AssertString(szPath.Text(), pcTop->GetFile()->sSource.szSchematic.Text());
	AssertFalse(pcTop->GetFile()->sSource.bPinsPlaced);

	psFile = sTest.cCircuits.GetFile(1);
	AssertString(GetBoardFilesPath(&szPath, BOARD_FILES_LOGICIM _FS_ "Reset" _FS_ "Power and Reset.xml"), psFile->szPath.Text());
	AssertFalse(cFileUtil.Exists(szPath.Text()));
	pcReset = sTest.cCircuits.GetMain(psFile);
	AssertString("Power and Reset", pcReset->GetTypeName());
	AssertString(GetBoardFilesPath(&szPath, BOARD_FILES_KICAD _FS_ "Reset" _FS_ "Power and Reset.kicad_sch"), psFile->sSource.szSchematic.Text());
	AssertInt(KICAD_SCHEM_IMPORTER_VERSION, psFile->sSource.iMadeWith);
	AssertTrue(HashKicadSchematic(szPath.Text()) == psFile->sSource.uiSchematic);
	AssertTrue(psFile->sSource.uiSchematic != 0);
	AssertTrue(psFile->sSource.bPinsPlaced);
	AssertFalse(sTest.cCircuits.IsEdited(psFile));
	AssertFalse(sTest.cCircuits.IsEdited(sTest.cCircuits.GetOwnFile()));

	uiInstances = 0;
	for (i = 0; i < pcTop->NumComponents(); i++)
	{
		if (pcTop->GetComponent(i)->GetCircuitInstanceView() != NULL)
		{
			pcInstance = (CSubcircuitInstanceView*)pcTop->GetComponent(i);
			AssertPointer(pcReset, pcInstance->GetInstanceCircuitView());
			AssertString(psFile->szPath.Text(), pcInstance->GetFile());
			AssertInt(36, (int)strlen(pcInstance->GetSchematicSymbol()));
			uiInstances++;
		}
	}
	AssertSize(2, uiInstances);

	//Its connectors, and the circuit's pins for theirs.  A pin on a supply has none.
	AssertSize(5, psFile->sSource.apcConnectors.NumElements());
	AssertNotNull(psFile->sSource.GetConnector("J2"));
	AssertNull(psFile->sSource.GetConnector("J"));
	AssertSize(20, psFile->sSource.GetConnector("J2")->NumPins());
	AssertSize(20, psFile->sSource.GetConnector("J2")->NumPlaces());
	uiInstances = 0;
	for (i = 0; i < 20; i++)
	{
		pcPin = FindConnectorPin(pcReset, "J2", psFile->sSource.GetConnector("J2")->GetPlaceNumber(i));
		if (pcPin != NULL)
		{
			AssertTrue(pcPin->IsConnectorPin("J2", psFile->sSource.GetConnector("J2")->GetPlaceNumber(i)));
			AssertFalse(pcPin->IsConnectorPin("J", "2"));
			uiInstances++;
		}
	}
	AssertTrue((uiInstances > 0) && (uiInstances < 20));
	szPath.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A socket's signal that the board in it ties to 3.3V is on 3.3V, whether
// the board is converted or its file is used.  The board's 5V isn't put on
// the host's 5V_{7}, which supplies it.
//
//////////////////////////////////////////////////////////////////////////
static void TestBoardFilesPresent(void)
{
	SBoardFilesTest		sTest;
	CCircuitView*		pcTop;
	CFileUtil			cFileUtil;
	CChars				szPath;
	SProjectFile*		psFile;
	int					i;

	sTest.Init();
	cFileUtil.TouchDir(BOARD_FILES_KICAD _FS_ "Card" _FS_ "Card.kicad_sch", true);
	cFileUtil.TouchDir(BOARD_FILES_KICAD _FS_ "Socket" _FS_ "Socket.kicad_sch", true);
	WriteTestSchematic(BOARD_FILES_KICAD _FS_ "Card" _FS_ "Card.kicad_sch", "J1 Edge; pas P 1 5V; pas P 2 GND; pas P 3 3.3V; pas P 4 X\nIC1 74LVC1G04; in A 2 X; out Y 4 -; pas GND 3 GND; pas 3V 5 3.3V\n");
	WriteTestSchematic(BOARD_FILES_KICAD _FS_ "Socket" _FS_ "Socket.kicad_sch", "J1 Edge; pas P 1 5V_{7}; pas P 2 GND; pas P 3 PRESENT; pas P 4 X\n"
		"B1 Card Schematic=../Card/Card.kicad_sch; pas 5V 1 5V_{7}; pas GND 2 GND; pas Present 3 PRESENT; pas X 4 X\nR1 10k; pas ~ 1 PRESENT; pas ~ 2 GND\n");
	szPath.Init();
	for (i = 0; i < 2; i++)
	{
		pcTop = sTest.cImporter.Import(GetBoardFilesPath(&szPath, BOARD_FILES_KICAD _FS_ "Socket" _FS_ "Socket.kicad_sch"));
		AssertNotNull(pcTop);
		AssertNotNull(pcTop->FindComponent("3.3V"));
		AssertNull(pcTop->FindComponent("5V"));
		psFile = sTest.cCircuits.GetFile(1);
		AssertString("5V", psFile->sSource.GetConnector("J1")->GetSupply("1"));
		AssertString("3.3V", psFile->sSource.GetConnector("J1")->GetSupply("3"));
		AssertString("", psFile->sSource.GetConnector("J1")->GetSupply("4"));
		AssertString("", psFile->sSource.GetConnector("J1")->GetSupply("5"));
		cFileUtil.TouchDir(psFile->szPath.Text(), true);
		AssertTrue(SaveProjectFile(&sTest.cCircuits, psFile));
		sTest.Restart();
	}
	szPath.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A wire to a hidden pin of a board's symbol joins it, as in KiCad: GND into
// the board's inverter comes out high on the host, through the hidden Y.
//
//////////////////////////////////////////////////////////////////////////
static void TestBoardFilesHiddenPin(void)
{
	SBoardFilesTest				sTest;
	CCircuitView*				pcTop;
	CFileUtil					cFileUtil;
	CChars						szPath;
	CViewPaths					cPaths;
	CViewPath*					pcPath;
	CPin*						pcPin;
	Ptr<CCircuitSimulation>		pSimulation;
	float32						fVoltage;

	sTest.Init();
	cFileUtil.TouchDir(BOARD_FILES_KICAD _FS_ "Card" _FS_ "Card.kicad_sch", true);
	cFileUtil.TouchDir(BOARD_FILES_KICAD _FS_ "Socket" _FS_ "Shown.kicad_sch", true);
	WriteTestSchematic(BOARD_FILES_KICAD _FS_ "Card" _FS_ "Card.kicad_sch", "J1 Edge; pas P 1 3.3V; pas P 2 GND; pas P 3 A; pas P 4 Y\nIC1 74LVC1G04; in A 2 A; out Y 4 Y; pas GND 3 GND; pas 3V 5 3.3V\n");
	WriteTestSchematic(BOARD_FILES_KICAD _FS_ "Socket" _FS_ "Shown.kicad_sch", "J1 Edge; pas P 1 3.3V; pas P 2 GND; pas P 3 OUT\n"
		"B1 Card Schematic=../Card/Card.kicad_sch; pas 3V 1 3.3V; pas GND 2 GND; in In 3 GND; out Hidden 4 OUT\n");
	CopyTestSchematic(BOARD_FILES_KICAD _FS_ "Socket" _FS_ "Shown.kicad_sch", BOARD_FILES_KICAD _FS_ "Socket" _FS_ "Socket.kicad_sch", "(length 0) (name \"Hidden\")", "(length 0) (hide yes) (name \"Hidden\")");
	szPath.Init();
	pcTop = sTest.cImporter.Import(GetBoardFilesPath(&szPath, BOARD_FILES_KICAD _FS_ "Socket" _FS_ "Socket.kicad_sch"));
	AssertNotNull(pcTop);
	AssertNotNull(pcTop->FindComponent("OUT"));

	cPaths.Init();
	pcPath = cPaths.AddTop(pcTop);
	pSimulation = OTMallocHeldByRoot<CCircuitSimulation>("Hidden");
	AssertTrue(pcTop->CreateSimulation(pcPath, &pSimulation, &sTest.cFamilies));
	pSimulation->RunToTime(NanosecondsToTime((int64)2000000));
	pcPin = (CPin*)pcTop->FindComponent("OUT")->GetComponent(pcPath, &pSimulation);
	AssertNotNull(pcPin);
	fVoltage = pcPin->GetTracePort(0)->GetTrace()->GetVoltage(pSimulation->GetTime());
	AssertTrue(IsVoltage(fVoltage));
	//LVC's output, at next to no load, is 0.2V from its supply.
	AssertFloat(3.1f, fVoltage, 2);
	ORoot()->Remove(pSimulation);
	pSimulation = NULL;
	cPaths.Kill();
	szPath.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A board whose file is there is used as it is: what draws it is as if it
// had been converted.  One whose file has gone is converted again, for the
// file that includes it too.
//
//////////////////////////////////////////////////////////////////////////
static void TestBoardFilesUsed(void)
{
	SBoardFilesTest			sTest;
	CArrayProjectFilePtr	apsFiles;
	CFileUtil				cFileUtil;
	CChars					szPath;
	CCircuitView*			pcTop;
	SLogConfig				sLogConfig;

	sTest.Init();
	MakeTestBoards();
	ImportTestBoard(&sTest, BOARD_FILES_KICAD _FS_ "Main" _FS_ "Main.kicad_sch", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml");
	AssertTrue(cFileUtil.Exists(BOARD_FILES_LOGICIM _FS_ "Reset" _FS_ "Power and Reset.xml"));

	sTest.Restart();
	ImportTestBoard(&sTest, BOARD_FILES_KICAD _FS_ "Main" _FS_ "Main.kicad_sch", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Again.xml");
	AssertFile(BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Again.xml");
	AssertSize(2, sTest.cImporter.NumBoards());
	AssertTrue(sTest.cImporter.GetBoard((size)0)->IsConverted());
	AssertFalse(sTest.cImporter.GetBoard(1)->IsConverted());
	apsFiles.Init();
	sTest.cImporter.GetConvertedFiles(&apsFiles);
	AssertSize(1, apsFiles.NumElements());
	AssertTrue(apsFiles.GetPtr(0)->IsOwn());
	apsFiles.Kill();

	//A board that draws Main, whose file is there but not that of the board that Main includes.  Main has no
	//connector, so it's a placeholder.
	CopyTestSchematic(BOARD_FILES_KICAD _FS_ "Main" _FS_ "Main.kicad_sch", BOARD_FILES_KICAD _FS_ "Outer" _FS_ "Outer.kicad_sch", "../Reset/Power and Reset", "../Main/Main");
	AssertTrue(cFileUtil.Delete(BOARD_FILES_LOGICIM _FS_ "Reset" _FS_ "Power and Reset.xml"));
	sTest.Restart();
	szPath.Init();
	sLogConfig = gcLogger.SetSilent();
	pcTop = sTest.cImporter.Import(GetBoardFilesPath(&szPath, BOARD_FILES_KICAD _FS_ "Outer" _FS_ "Outer.kicad_sch"));
	gcLogger.SetConfig(&sLogConfig);
	AssertNotNull(pcTop);
	AssertSize(3, sTest.cImporter.NumBoards());
	AssertSize(3, sTest.cCircuits.NumFiles());
	AssertFalse(sTest.cImporter.GetBoard(1)->IsConverted());
	AssertTrue(sTest.cImporter.GetBoard(2)->IsConverted());
	AssertFalse(sTest.cCircuits.FindFile(GetBoardFilesPath(&szPath, BOARD_FILES_LOGICIM _FS_ "Reset" _FS_ "Power and Reset.xml"))->bMissing);
	AssertSize(2, sTest.cImporter.NumFaults(KSBF_NoConnector));

	//One whose file wasn't converted from KiCad is a placeholder.
	AssertTrue(cFileUtil.Copy("Input" _FS_ "Logicim" _FS_ "Two Headers.xml", BOARD_FILES_LOGICIM _FS_ "Reset" _FS_ "Power and Reset.xml"));
	sTest.Restart();
	sLogConfig = gcLogger.SetSilent();
	pcTop = sTest.cImporter.Import(GetBoardFilesPath(&szPath, BOARD_FILES_KICAD _FS_ "Main" _FS_ "Main.kicad_sch"));
	gcLogger.SetConfig(&sLogConfig);
	AssertNotNull(pcTop);
	AssertSize(2, sTest.cImporter.NumFaults(KSBF_File));
	szPath.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// What GetKicadSchemChangesText says of the project of the file.
//
//////////////////////////////////////////////////////////////////////////
static void AssertKicadSchemChanges(const char* szExpected, const char* szFile)
{
	CCircuitViews	cCircuits;
	CChars			szText;

	cCircuits.Init();
	AssertTrue(LoadCircuitsFile(&cCircuits, "Main", NULL, NULL, szFile));
	szText.Init();
	GetKicadSchemChangesText(&cCircuits, &szText, 1);
	AssertString(szExpected, szText.Text());
	szText.Kill();
	cCircuits.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A project knows when a schematic has changed since it was converted, but
// not when only its line ends have, and when the importer has.
//
//////////////////////////////////////////////////////////////////////////
static void TestBoardFilesChanged(void)
{
	SBoardFilesTest		sTest;
	CFileUtil			cFileUtil;

	sTest.Init();
	MakeTestBoards();
	ImportTestBoard(&sTest, BOARD_FILES_KICAD _FS_ "Main" _FS_ "Main.kicad_sch", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml");
	AssertKicadSchemChanges("", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml");
	CopyTestSchematic("Input" _FS_ "Power and Reset.kicad_sch", BOARD_FILES_KICAD _FS_ "Reset" _FS_ "Power and Reset.kicad_sch", "\n", "\r\n");
	AssertKicadSchemChanges("", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml");
	CopyTestSchematic("Input" _FS_ "Power and Reset.kicad_sch", BOARD_FILES_KICAD _FS_ "Reset" _FS_ "Power and Reset.kicad_sch", "eeschema", "Eeschema");
	AssertKicadSchemChanges("Boards whose KiCad schematic has changed since they were converted: 1\n    Power and Reset\n", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml");
	AssertTrue(cFileUtil.Delete(BOARD_FILES_KICAD _FS_ "Reset" _FS_ "Power and Reset.kicad_sch"));
	AssertKicadSchemChanges("Boards whose KiCad schematic isn't there any more: 1\n    Power and Reset\n", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml");

	MakeTestBoards();
	CopyTestSchematic(BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml", "madeWith=\"", "madeWith=\"-");
	CopyTestSchematic(BOARD_FILES_LOGICIM _FS_ "Reset" _FS_ "Power and Reset.xml", BOARD_FILES_LOGICIM _FS_ "Reset" _FS_ "Power and Reset.xml", "madeWith=\"", "madeWith=\"-");
	AssertKicadSchemChanges("Boards converted by an older LogiCim, which would convert them otherwise now: 2\n    Main\n    and 1 more\n", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml");
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The board of the schematic converted again into psTest's circuits, and put
// in place of the editor's project's, whose file is szProject.
//
//////////////////////////////////////////////////////////////////////////
static bool ConvertTestBoardAgain(SBoardFilesTest* psTest, CCircuitEditor* pcEditor, const char* szSchematic, const char* szFile, const char* szProject)
{
	CArrayChars				aszSchematics;
	CArrayChars				aszFiles;
	CArrayProjectFilePtr	apsFiles;
	CChars					szPath;
	bool					bResult;

	psTest->Restart();
	aszSchematics.Init();
	aszFiles.Init();
	szPath.Init();
	aszSchematics.Add(GetBoardFilesPath(&szPath, szSchematic));
	aszFiles.Add(GetBoardFilesPath(&szPath, szFile));
	szPath.Kill();
	AssertTrue(psTest->cImporter.Begin(&aszSchematics, &aszFiles));
	AssertNotNull(psTest->cImporter.End());
	aszFiles.Kill();
	aszSchematics.Kill();
	apsFiles.Init();
	psTest->cImporter.GetConvertedFiles(&apsFiles);
	AssertSize(1, apsFiles.NumElements());
	bResult = pcEditor->ReplaceFiles(&psTest->cCircuits, &apsFiles, szProject);
	apsFiles.Kill();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// The names of the files the editor would write, as many as are given.
//
//////////////////////////////////////////////////////////////////////////
static void AssertBoardFilesToSave(CCircuitEditor* pcEditor, size uiExpected)
{
	CArrayProjectFilePtr	apsChanged;
	CArrayProjectFilePtr	apsOnDisk;

	apsChanged.Init();
	apsOnDisk.Init();
	pcEditor->GetChangedFiles(&apsChanged, &apsOnDisk);
	AssertSize(uiExpected, apsChanged.NumElements());
	AssertSize(0, apsOnDisk.NumElements());
	apsOnDisk.Kill();
	apsChanged.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A sub-board converted again takes the place of the project's: a pin it now
// has by another name is, on its instances too, and undo brings the old one
// back.  None of that is an edit.  Then the project's own board.
//
//////////////////////////////////////////////////////////////////////////
static void TestBoardFilesConvertedAgain(void)
{
	SBoardFilesTest				sTest;
	Ptr<CCircuitEditor>			pEditor;
	CCircuitViews*				pcCircuits;
	SProjectFile*				psFile;
	size						uiTraces;
	size						uiPins;
	CCircuitView*				pcMain;
	CSubcircuitInstanceView*	pcInstance;
	size						i;

	sTest.Init();
	MakeTestBoards();
	ImportTestBoard(&sTest, BOARD_FILES_KICAD _FS_ "Main" _FS_ "Main.kicad_sch", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml");
	pEditor = OTMallocHeldByRoot<CCircuitEditor>(&sTest.cFamilies, sTest.pFonts);
	AssertTrue(pEditor->Load(BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml"));
	pcCircuits = pEditor->GetCircuits();
	AssertFalse(pcCircuits->IsEdited(pcCircuits->GetOwnFile()));
	AssertFalse(pcCircuits->IsEdited(pcCircuits->GetFile(1)));
	uiTraces = pcCircuits->Get("Main")->NumTraces();

	//The same again changes nothing to save.
	AssertTrue(ConvertTestBoardAgain(&sTest, &pEditor, BOARD_FILES_KICAD _FS_ "Reset" _FS_ "Power and Reset.kicad_sch", BOARD_FILES_LOGICIM _FS_ "Reset" _FS_ "Power and Reset.xml", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml"));
	pcCircuits = pEditor->GetCircuits();
	AssertBoardFilesToSave(&pEditor, 0);
	AssertSize(2, pcCircuits->NumFiles());
	AssertSize(uiTraces, pcCircuits->Get("Main")->NumTraces());

	CopyTestSchematic("Input" _FS_ "Power and Reset.kicad_sch", BOARD_FILES_KICAD _FS_ "Reset" _FS_ "Power and Reset.kicad_sch", "~{Reset}_{5V}", "~{Reset}_{5VA}");
	AssertTrue(ConvertTestBoardAgain(&sTest, &pEditor, BOARD_FILES_KICAD _FS_ "Reset" _FS_ "Power and Reset.kicad_sch", BOARD_FILES_LOGICIM _FS_ "Reset" _FS_ "Power and Reset.xml", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml"));
	pcCircuits = pEditor->GetCircuits();
	psFile = pcCircuits->GetFile(1);
	AssertFalse(pcCircuits->IsEdited(pcCircuits->GetOwnFile()));
	AssertFalse(pcCircuits->IsEdited(psFile));
	AssertBoardFilesToSave(&pEditor, 1);
	pcMain = pcCircuits->Get("Main");
	uiPins = 0;
	for (i = 0; i < pcMain->NumComponents(); i++)
	{
		if (pcMain->GetComponent(i)->GetCircuitInstanceView() != NULL)
		{
			pcInstance = (CSubcircuitInstanceView*)pcMain->GetComponent(i);
			uiPins += (pcInstance->GetPin("~{Reset}_{5VA}") != NULL) ? 1 : 0;
			AssertNull(pcInstance->GetPin("~{Reset}_{5V}"));
		}
	}
	AssertSize(2, uiPins);

	AssertTrue(pEditor->Undo());
	AssertBoardFilesToSave(&pEditor, 0);
	AssertTrue(pEditor->Redo());

	//The project's own board, whose pins stay as they were: nothing drew it.
	AssertTrue(ConvertTestBoardAgain(&sTest, &pEditor, BOARD_FILES_KICAD _FS_ "Main" _FS_ "Main.kicad_sch", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml"));
	pcCircuits = pEditor->GetCircuits();
	AssertSize(2, pcCircuits->NumFiles());
	AssertString("Main", pcCircuits->GetMain(pcCircuits->GetOwnFile())->GetTypeName());
	AssertFalse(pcCircuits->IsEdited(pcCircuits->GetOwnFile()));
	AssertTrue(pEditor->Save(BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml"));
	AssertKicadSchemChanges("", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml");

	ORoot()->Remove(pEditor);
	pEditor = NULL;
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Marks on a board's faults are in its file, which marking one changes without
// it counting as edited, and undo takes them back.  They stay when it's
// converted again, by itself or with its folder, and those on a part or a
// connector's pin it no longer has are told of.
//
//////////////////////////////////////////////////////////////////////////
static void TestBoardFilesMarks(void)
{
	SBoardFilesTest			sTest;
	Ptr<CCircuitEditor>		pEditor;
	CCircuitViews*			pcCircuits;
	SProjectFile*			psFile;
	SFaultMark				sMark;
	SCircuitTest			sTable;
	CArrayChars				aszSchematics;
	CArrayChars				aszFiles;
	CArrayChars				aszNone;
	CArrayChars				aszGone;
	CArrayProjectFilePtr	apsConverted;
	CArrayKicadSchemMachine	asMachines;
	CArrayKicadSchemMarks	asMarks;

	sTest.Init();
	MakeTestBoards();
	ImportTestBoard(&sTest, BOARD_FILES_KICAD _FS_ "Main" _FS_ "Main.kicad_sch", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml");
	pEditor = OTMallocHeldByRoot<CCircuitEditor>(&sTest.cFamilies, sTest.pFonts);
	AssertTrue(pEditor->Load(BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml"));
	pcCircuits = pEditor->GetCircuits();
	psFile = FindSchematicFile(pcCircuits, pcCircuits->GetFile(1)->sSource.szSchematic.Text());
	AssertPointer(pcCircuits->GetFile(1), psFile);
	AssertNull(FindSchematicFile(pcCircuits, "Nowhere.kicad_sch"));

	sMark.Init(FM_Recorded, "Not driven", "IC3", "", "2", "4 & 5");
	pEditor->SetFaultMark(psFile, &sMark);
	AssertBoardFilesToSave(&pEditor, 1);
	AssertFalse(pEditor->GetCircuits()->IsEdited(pEditor->GetCircuits()->GetFile(1)));
	AssertTrue(pEditor->Undo());
	AssertBoardFilesToSave(&pEditor, 0);
	AssertSize(0, pEditor->GetCircuits()->GetFile(1)->cMarks.NumMarks());
	AssertTrue(pEditor->Redo());
	sMark.szPart.Set("J2");
	sMark.szPin.Set("20");
	sMark.eMark = FM_NotAFault;
	pEditor->SetFaultMark(pEditor->GetCircuits()->GetFile(1), &sMark);
	aszGone.Init();
	GetMarksGone(pEditor->GetCircuits(), pEditor->GetCircuits()->GetFile(1), &aszGone);
	AssertSize(0, aszGone.NumElements());
	sMark.szPin.Set("21");
	pEditor->SetFaultMark(pEditor->GetCircuits()->GetFile(1), &sMark);
	sMark.szPart.Set("IC99");
	pEditor->SetFaultMark(pEditor->GetCircuits()->GetFile(1), &sMark);
	sMark.Kill();
	sTable.Init("Powers up", "Power and Reset");
	sTable.AddColumn("18V Source");
	sTable.AddColumn("Nothing");
	sTable.AddRow("H .");
	pEditor->SetTest(pEditor->GetCircuits()->GetFile(1), &sTable);
	sTable.Kill();
	AssertFalse(pEditor->GetCircuits()->IsEdited(pEditor->GetCircuits()->GetFile(1)));

	//Converted again in the project.
	AssertTrue(ConvertTestBoardAgain(&sTest, &pEditor, BOARD_FILES_KICAD _FS_ "Reset" _FS_ "Power and Reset.kicad_sch", BOARD_FILES_LOGICIM _FS_ "Reset" _FS_ "Power and Reset.xml", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml"));
	AssertSize(4, pEditor->GetCircuits()->GetFile(1)->cMarks.NumMarks());
	AssertSize(1, pEditor->GetCircuits()->GetFile(1)->cTests.NumTests());
	AssertTrue(pEditor->Save(BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml"));
	ORoot()->Remove(pEditor);
	pEditor = NULL;

	//And with its folder.
	aszSchematics.Init();
	aszFiles.Init();
	aszNone.Init();
	FindBoardsToConvert(BOARD_FILES_LOGICIM _FS_ "Reset", &aszSchematics, &aszFiles, &aszNone, &aszNone);
	AssertSize(1, aszSchematics.NumElements());
	AssertSize(0, aszNone.NumElements());
	sTest.Restart();
	AssertTrue(sTest.cImporter.Begin(&aszSchematics, &aszFiles));
	AssertNotNull(sTest.cImporter.End());
	apsConverted.Init();
	sTest.cImporter.GetConvertedFiles(&apsConverted);
	AssertSize(1, SaveConvertedBoards(&sTest.cCircuits, &apsConverted, &aszNone));
	GetMarksGone(&sTest.cCircuits, apsConverted.GetPtr(0), &aszGone);
	AssertSize(2, aszGone.NumElements());
	AssertString("Power and Reset, Not driven, J2 pin 21 (Not a fault: 4 & 5)", aszGone.GetText(0));
	AssertString("Power and Reset, Not driven, IC99 pin 21 (Not a fault: 4 & 5)", aszGone.GetText(1));
	GetTestsGone(&sTest.cCircuits, apsConverted.GetPtr(0), &aszGone);
	AssertSize(3, aszGone.NumElements());
	AssertString("Test Powers up: Nothing isn't a pin of the circuit.", aszGone.GetText(2));
	apsConverted.Kill();
	aszSchematics.Kill();
	aszSchematics.Init();
	asMachines.Init();
	asMarks.Init();
	FindFolderSchematics(BOARD_FILES_LOGICIM _FS_ "Reset", &aszSchematics, &asMachines, &asMarks);
	AssertSize(1, asMarks.NumElements());
	AssertString(aszSchematics.GetText(0), asMarks.Get(0)->szSchematic.Text());
	AssertSize(4, asMarks.Get(0)->cMarks.NumMarks());
	AssertInt(FM_Recorded, asMarks.Get(0)->cMarks.GetMark(0)->eMark);
	AssertString("4 & 5", asMarks.Get(0)->cMarks.GetMark(0)->szText.Text());
	KillRecords(&asMarks);
	asMachines.Kill();

	aszGone.Kill();
	aszNone.Kill();
	aszFiles.Kill();
	aszSchematics.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Every board under a folder converted again: not one changed in LogiCim,
// nor one whose schematic has gone, and an XML that isn't a board is left
// alone.  One no symbol places in the run keeps where its pins were.
//
//////////////////////////////////////////////////////////////////////////
static void TestBoardFilesFolder(void)
{
	SBoardFilesTest			sTest;
	CArrayChars				aszSchematics;
	CArrayChars				aszFiles;
	CArrayChars				aszEdited;
	CArrayChars				aszGone;
	CArrayChars				aszAll;
	CArrayKicadSchemMachine	asMachines;
	CArrayKicadSchemMarks	asMarks;
	CArrayChars				aszNotWritten;
	CArrayProjectFilePtr	apsConverted;
	CFileUtil				cFileUtil;
	size					i;

	sTest.Init();
	MakeTestBoards();
	CopyTestSchematic("Input" _FS_ "Power and Reset.kicad_sch", BOARD_FILES_KICAD _FS_ "Edited" _FS_ "Edited.kicad_sch");
	CopyTestSchematic("Input" _FS_ "Power and Reset.kicad_sch", BOARD_FILES_KICAD _FS_ "Gone" _FS_ "Gone.kicad_sch");
	ImportTestBoard(&sTest, BOARD_FILES_KICAD _FS_ "Main" _FS_ "Main.kicad_sch", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml");
	sTest.Restart();
	ImportTestBoard(&sTest, BOARD_FILES_KICAD _FS_ "Edited" _FS_ "Edited.kicad_sch", BOARD_FILES_LOGICIM _FS_ "Edited" _FS_ "Edited.xml");
	sTest.Restart();
	ImportTestBoard(&sTest, BOARD_FILES_KICAD _FS_ "Gone" _FS_ "Gone.kicad_sch", BOARD_FILES_LOGICIM _FS_ "Gone" _FS_ "Gone.xml");
	CopyTestSchematic(BOARD_FILES_LOGICIM _FS_ "Edited" _FS_ "Edited.xml", BOARD_FILES_LOGICIM _FS_ "Edited" _FS_ "Edited.xml", "~{Reset}_{5V}", "Moved");
	AssertTrue(cFileUtil.Delete(BOARD_FILES_KICAD _FS_ "Gone" _FS_ "Gone.kicad_sch"));
	AssertTrue(cFileUtil.Copy("Input" _FS_ "Logicim" _FS_ "Two Headers.xml", BOARD_FILES_LOGICIM _FS_ "Own.xml"));
	AssertTrue(cFileUtil.Copy(BOARD_FILES_LOGICIM _FS_ "Reset" _FS_ "Power and Reset.xml", BOARD_FILES _FS_ "Reset.xml"));

	aszSchematics.Init();
	aszFiles.Init();
	aszEdited.Init();
	aszGone.Init();
	FindBoardsToConvert(BOARD_FILES_LOGICIM, &aszSchematics, &aszFiles, &aszEdited, &aszGone);
	AssertSize(2, aszSchematics.NumElements());
	AssertSize(2, aszFiles.NumElements());
	AssertTrue(aszFiles.Get(0)->EndsWith("Main.xml"));
	AssertTrue(aszSchematics.Get(1)->EndsWith("Power and Reset.kicad_sch"));
	AssertSize(1, aszEdited.NumElements());
	AssertTrue(aszEdited.Get(0)->EndsWith("Edited.xml"));
	AssertSize(1, aszGone.NumElements());
	AssertTrue(aszGone.Get(0)->EndsWith("Gone.xml"));

	//All four boards' schematics are to be checked for faults.
	aszAll.Init();
	asMachines.Init();
	asMarks.Init();
	FindFolderSchematics(BOARD_FILES_LOGICIM, &aszAll, &asMachines, &asMarks);
	AssertSize(0, asMachines.NumElements());
	asMachines.Kill();
	AssertSize(4, asMarks.NumElements());
	KillRecords(&asMarks);
	AssertSize(4, aszAll.NumElements());
	AssertTrue(aszAll.Get(0)->EndsWith("Edited.kicad_sch"));
	AssertTrue(aszAll.Get(1)->EndsWith("Gone.kicad_sch"));
	AssertTrue(aszAll.Get(2)->EndsWith("Main.kicad_sch"));
	AssertTrue(aszAll.Get(3)->EndsWith("Power and Reset.kicad_sch"));
	aszAll.Kill();

	//The same schematics make the same files, both in one run and the board alone.  A project's own says what it included
	//too, which only saving the project writes.
	aszNotWritten.Init();
	for (i = 0; i < 2; i++)
	{
		sTest.Restart();
		AssertTrue(sTest.cImporter.Begin(&aszSchematics, &aszFiles));
		AssertNotNull(sTest.cImporter.End());
		apsConverted.Init();
		sTest.cImporter.GetConvertedFiles(&apsConverted);
		AssertSize(2, apsConverted.NumElements());
		AssertSize(2, SaveConvertedBoards(&sTest.cCircuits, &apsConverted, &aszNotWritten));
		apsConverted.Kill();
		if (i == 0)
		{
			AssertTrue(cFileUtil.Copy(BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml", BOARD_FILES _FS_ "Main.xml"));
		}
	}
	AssertFile(BOARD_FILES _FS_ "Main.xml", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml");
	AssertFile(BOARD_FILES _FS_ "Reset.xml", BOARD_FILES_LOGICIM _FS_ "Reset" _FS_ "Power and Reset.xml");

	aszSchematics.Remove((size)0);
	aszFiles.Remove((size)0);
	sTest.Restart();
	AssertTrue(sTest.cImporter.Begin(&aszSchematics, &aszFiles));
	AssertNotNull(sTest.cImporter.End());
	apsConverted.Init();
	sTest.cImporter.GetConvertedFiles(&apsConverted);
	AssertSize(1, SaveConvertedBoards(&sTest.cCircuits, &apsConverted, &aszNotWritten));
	apsConverted.Kill();
	AssertFile(BOARD_FILES _FS_ "Reset.xml", BOARD_FILES_LOGICIM _FS_ "Reset" _FS_ "Power and Reset.xml");

	//Converted alone with a pin renamed, it leaves the board that draws it one to convert, not one changed in LogiCim.
	CopyTestSchematic("Input" _FS_ "Power and Reset.kicad_sch", BOARD_FILES_KICAD _FS_ "Reset" _FS_ "Power and Reset.kicad_sch", "~{Reset}_{5V}", "~{Reset}_{5VA}");
	sTest.Restart();
	AssertTrue(sTest.cImporter.Begin(&aszSchematics, &aszFiles));
	AssertNotNull(sTest.cImporter.End());
	apsConverted.Init();
	sTest.cImporter.GetConvertedFiles(&apsConverted);
	AssertSize(1, SaveConvertedBoards(&sTest.cCircuits, &apsConverted, &aszNotWritten));
	apsConverted.Kill();
	aszFiles.ReInit();
	aszEdited.ReInit();
	FindBoardsToConvert(BOARD_FILES_LOGICIM, &aszSchematics, &aszFiles, &aszEdited, &aszGone);
	AssertSize(2, aszFiles.NumElements());
	AssertTrue(aszFiles.Get(0)->EndsWith("Main.xml"));
	AssertSize(1, aszEdited.NumElements());
	AssertTrue(aszEdited.Get(0)->EndsWith("Edited.xml"));
	AssertSize(0, aszNotWritten.NumElements());
	aszNotWritten.Kill();
	aszGone.Kill();
	aszEdited.Kill();
	aszFiles.Kill();
	aszSchematics.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// KICAD_SCHEM_IMPORTER_VERSION is raised when an import makes other circuits
// than it did, or the boards converted before wouldn't be known to be out of
// date.  If this fails with the circuits of Input/Logicim changed: raise the
// version, and put the hash it gives here, which the version is part of.
//
//////////////////////////////////////////////////////////////////////////
static void TestKicadSchemImporterVersion(void)
{
	CFileUtil	cFileUtil;
	CArrayChars	aszFiles;
	uint64		uiHash;
	size		i;
	CChars		szHash;
	CChars		szExpected;

	aszFiles.Init();
	cFileUtil.FindFilesWithExtension("Input" _FS_ "Logicim", "xml", &aszFiles);
	AssertTrue(aszFiles.NumElements() > 20);
	uiHash = KICAD_SCHEM_IMPORTER_VERSION;
	for (i = 0; i < aszFiles.NumElements(); i++)
	{
		uiHash += HashKicadSchematic(aszFiles.GetText(i));
	}
	aszFiles.Kill();
	szExpected.Init();
	szExpected.AppendHex(IMPORTED_HASH);
	szHash.Init();
	szHash.AppendHex(uiHash);
	AssertString(szExpected.Text(), szHash.Text());
	szHash.Kill();
	szExpected.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The part the fault is of, "path index name" and the circuit the path is
// from, or nothing if there's none.  szProject is the project's file.
//
//////////////////////////////////////////////////////////////////////////
static void AssertFaultPart(const char* szExpected, SBoardFilesTest* psTest, const char* szProject, CCircuitView* pcTop, SKicadSchemFault* psFault, const char* szDesign, const char* szPath)
{
	SKicadSchemFaultPlace			sPlace;
	SKicadSchemFaultPart			sPart;
	CArrayCircuitInstanceViewPtr	apcPath;
	CCircuitView*					pcCircuit;
	CChars							szText;

	sPlace.szDesign.Init();
	GetBoardFilesPath(&sPlace.szDesign, szDesign);
	sPlace.szPath.Init(szPath);
	szText.Init();
	sPart.Init();
	if (FindFaultPart(&psTest->cCircuits, szProject, pcTop, psFault, &sPlace, &sPart))
	{
		apcPath.Init();
		pcCircuit = FindInstancePath(sPart.pcFrom, sPart.szPath.Text(), &apcPath);
		apcPath.Kill();
		szText.Append(sPart.pcFrom->GetTypeName());
		szText.Append(" [");
		szText.Append(sPart.szPath);
		szText.Append("] ");
		szText.Append(pcCircuit->GetComponent(sPart.uiComponent)->GetName());
	}
	AssertString(szExpected, szText.Text());
	sPart.Kill();
	szText.Kill();
	sPlace.szPath.Kill();
	sPlace.szDesign.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A fault's part is found in the project's circuits by its symbol, or by its
// reference if no part has that, in the instance of its board that it's at;
// from the circuit simulated if the fault's board is in it.
//
//////////////////////////////////////////////////////////////////////////
static void TestBoardFilesFaultPart(void)
{
	SBoardFilesTest		sTest;
	SKicadSchemFault	sFault;
	CCircuitView*		pcMain;
	CCircuitView*		pcReset;
	CComponentView*		pcPart;
	CArrayChars			aszSchematics;
	CChars				szPath;

	sTest.Init();
	MakeTestBoards();
	szPath.Init();
	pcMain = sTest.cImporter.Import(GetBoardFilesPath(&szPath, BOARD_FILES_KICAD _FS_ "Main" _FS_ "Main.kicad_sch"));
	AssertNotNull(pcMain);
	pcReset = pcMain->FindInstance("B2")->GetCircuitInstanceView()->GetInstanceCircuitView();
	pcPart = pcReset->FindComponent("IC3");
	AssertNotNull(pcPart);

	aszSchematics.Init();
	GetProjectSchematics(&sTest.cCircuits, &aszSchematics);
	AssertSize(2, aszSchematics.NumElements());
	aszSchematics.Kill();

	sFault.szReference.Init("Renamed");
	sFault.szSymbol.Init(pcPart->GetSchematicSymbol());
	AssertFaultPart("Main [1:B2] IC3", &sTest, "", pcMain, &sFault, BOARD_FILES_KICAD _FS_ "Main" _FS_ "Main.kicad_sch", "B2");
	AssertFaultPart("Power and Reset [] IC3", &sTest, "", pcReset, &sFault, BOARD_FILES_KICAD _FS_ "Reset" _FS_ "Power and Reset.kicad_sch", "");
	AssertFaultPart("", &sTest, "", pcMain, &sFault, BOARD_FILES_KICAD _FS_ "Main" _FS_ "Main.kicad_sch", "B1/B9");
	sFault.szReference.Kill();
	sFault.szSymbol.Kill();

	sFault.szReference.Init("IC3");
	sFault.szSymbol.Init("Another");
	AssertFaultPart("Main [1:B2] IC3", &sTest, "", pcMain, &sFault, BOARD_FILES_KICAD _FS_ "Main" _FS_ "Main.kicad_sch", "B2");
	AssertFaultPart("", &sTest, "", pcMain, &sFault, BOARD_FILES_KICAD _FS_ "Main" _FS_ "Main.kicad_sch", "B9");
	AssertFaultPart("", &sTest, "", pcMain, &sFault, BOARD_FILES_KICAD _FS_ "Gone" _FS_ "Gone.kicad_sch", "");
	sFault.szReference.Kill();
	sFault.szReference.Init("IC99");
	AssertFaultPart("", &sTest, "", pcMain, &sFault, BOARD_FILES_KICAD _FS_ "Main" _FS_ "Main.kicad_sch", "B2");
	sFault.szSymbol.Kill();
	sFault.szReference.Kill();
	szPath.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A project with plugs is a machine: of its boards, by their names in it and
// their schematics, and its plugs.  A fault's part is found in it by the
// board's name.
//
//////////////////////////////////////////////////////////////////////////
static void TestBoardFilesMachine(void)
{
	SBoardFilesTest			sTest;
	SKicadSchemFault		sFault;
	SKicadSchemMachine*		psMachine;
	CArrayKicadSchemMachine	asMachines;
	CArrayKicadSchemMarks	asMarks;
	CArrayChars				aszSchematics;
	CTextFile				cFile;
	CFileUtil				cFileUtil;

	sTest.Init();
	MakeTestBoards();
	ImportTestBoard(&sTest, BOARD_FILES_KICAD _FS_ "Main" _FS_ "Main.kicad_sch", BOARD_FILES_LOGICIM _FS_ "Main" _FS_ "Main.xml");
	cFile.Init("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Logicim version=\"2\">\n<Circuits>\n<Include file=\"../Main/Main.xml\"/>\n<Circuit type=\"Both\">\n"
		"<Subcircuit name=\"Left\" x=\"0\" y=\"0\" rotation=\"East\" type=\"Main\" file=\"../Main/Main.xml\" left=\"-7\" top=\"-2\" right=\"14\" bottom=\"3\" typeY=\"-0.6\" nameY=\"0.8\"/>\n"
		"<Subcircuit name=\"Right\" x=\"60\" y=\"0\" rotation=\"East\" type=\"Main\" file=\"../Main/Main.xml\" left=\"-7\" top=\"-2\" right=\"14\" bottom=\"3\" typeY=\"-0.6\" nameY=\"0.8\"/>\n"
		"<Plug name=\"\" x=\"30\" y=\"0\" rotation=\"East\" board1=\"Left\" connector1=\"J1\" board2=\"Right\" connector2=\"J2\" left=\"-6\" top=\"-1.3\" right=\"6\" bottom=\"1.3\"/>\n"
		"</Circuit>\n</Circuits>\n</Logicim>\n");
	cFileUtil.TouchDir(BOARD_FILES_LOGICIM _FS_ "Machines" _FS_ "Both.xml", true);
	AssertTrue(cFile.Write(BOARD_FILES_LOGICIM _FS_ "Machines" _FS_ "Both.xml"));
	cFile.Kill();

	aszSchematics.Init();
	asMachines.Init();
	asMarks.Init();
	FindFolderSchematics(BOARD_FILES_LOGICIM, &aszSchematics, &asMachines, &asMarks);
	KillRecords(&asMarks);
	AssertSize(2, aszSchematics.NumElements());
	AssertSize(1, asMachines.NumElements());
	psMachine = asMachines.Get(0);
	AssertTrue(psMachine->szFile.EndsWith("Both.xml"));
	AssertSize(2, psMachine->aszBoards.NumElements());
	AssertString("Left", psMachine->aszBoards.GetText(0));
	AssertString("Right", psMachine->aszBoards.GetText(1));
	AssertTrue(psMachine->aszSchematics.Get(1)->EndsWith("Main.kicad_sch"));
	AssertSize(1, psMachine->aaszPlugBoards[0].NumElements());
	AssertString("Left", psMachine->aaszPlugBoards[0].GetText(0));
	AssertString("J1", psMachine->aaszPlugConnectors[0].GetText(0));
	AssertString("Right", psMachine->aaszPlugBoards[1].GetText(0));
	AssertString("J2", psMachine->aaszPlugConnectors[1].GetText(0));
	psMachine->Kill();
	asMachines.Kill();
	aszSchematics.Kill();

	sTest.Restart();
	AssertTrue(LoadCircuitsFile(&sTest.cCircuits, NULL, NULL, NULL, BOARD_FILES_LOGICIM _FS_ "Machines" _FS_ "Both.xml"));
	sFault.szReference.Init("IC3");
	sFault.szSymbol.Init("Another");
	AssertFaultPart("Both [1:Right/1:B2] IC3", &sTest, BOARD_FILES_LOGICIM _FS_ "Machines" _FS_ "Both.xml", sTest.cCircuits.Get("Both"), &sFault, BOARD_FILES_LOGICIM _FS_ "Machines" _FS_ "Both.xml", "Right/B2");
	AssertFaultPart("", &sTest, BOARD_FILES_LOGICIM _FS_ "Machines" _FS_ "Both.xml", sTest.cCircuits.Get("Both"), &sFault, BOARD_FILES_LOGICIM _FS_ "Machines" _FS_ "Other.xml", "Right/B2");
	sFault.szSymbol.Kill();
	sFault.szReference.Kill();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemBoardFiles(void)
{
	BeginTests();
	DataIOInit();
	DataMemoryInit();

	TestBoardFilePaths();
	TestBoardFilesConverted();
	TestBoardFilesPresent();
	TestBoardFilesHiddenPin();
	TestBoardFilesUsed();
	TestBoardFilesChanged();
	TestBoardFilesConvertedAgain();
	TestBoardFilesMarks();
	TestBoardFilesFolder();
	TestBoardFilesFaultPart();
	TestBoardFilesMachine();
	TestKicadSchemImporterVersion();

	DataMemoryKill();
	DataIOKill();
	TestStatistics();
}

