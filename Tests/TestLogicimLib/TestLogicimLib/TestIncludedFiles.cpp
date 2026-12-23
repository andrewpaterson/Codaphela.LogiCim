#include <string.h>
#include "BaseLib/GlobalDataTypesIO.h"
#include "BaseLib/DataMemory.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/TextFile.h"
#include "BaseLib/Logger.h"
#include "BaseLib/XMLWriter.h"
#include "BaseLib/StringHelper.h"
#include "BaseLib/ConstructorCall.h"
#include "LogicimLib/BufferView.h"
#include "LogicimLib/ValueView.h"
#include "LogicimLib/PowerSourceView.h"
#include "LogicimLib/ComponentPlacement.h"
#include "LogicimLib/MemoryView.h"
#include "LogicimLib/CircuitFile.h"
#include "LogicimLib/ProjectFile.h"
#include "LogicimLib/SubcircuitInstanceView.h"
#include "TestLib/Assert.h"
#include "TestEditor.h"


#define INVERTER_FILE	"Output" _FS_ "Boards" _FS_ "Inverter.xml"
#define DOUBLE_FILE		"Output" _FS_ "Boards" _FS_ "Double" _FS_ "Double.xml"
#define MACHINE_FILE	"Output" _FS_ "Machine.xml"


//////////////////////////////////////////////////////////////////////////
//
// The key of an included file's circuit, from the file's name as the tests
// have it.
//
//////////////////////////////////////////////////////////////////////////
static const char* MakeTestKey(CChars* pszDest, const char* szFilename, const char* szTypeName)
{
	pszDest->Kill();
	GetFullPath(pszDest, szFilename);
	pszDest->Append(CIRCUIT_KEY_SEPARATOR);
	pszDest->Append(szTypeName);
	return pszDest->Text();
}


//////////////////////////////////////////////////////////////////////////
//
// The editor of a project just made.
//
//////////////////////////////////////////////////////////////////////////
static Ptr<CCircuitEditor> NewTestEditor(SEditorTest* psTest)
{
	return OTMallocHeldByRoot<CCircuitEditor>(&psTest->cFamilies, psTest->pFonts);
}


static void KillTestEditor(Ptr<CCircuitEditor>& pEditor)
{
	ORoot()->Remove(pEditor);
	pEditor = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit's instance iInstance among its instances, NULL if there are
// fewer.
//
//////////////////////////////////////////////////////////////////////////
static CSubcircuitInstanceView* GetTestInstance(CCircuitView* pcCircuit, int iInstance)
{
	size	i;

	for (i = 0; i < pcCircuit->NumComponents(); i++)
	{
		if ((pcCircuit->GetComponent(i)->GetCircuitInstanceView() != NULL) && (iInstance-- == 0))
		{
			return (CSubcircuitInstanceView*)pcCircuit->GetComponent(i);
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Places an instance of the circuit of the key at x, y in the circuit
// edited.
//
//////////////////////////////////////////////////////////////////////////
static CSubcircuitInstanceView* PlaceTestInstance(CCircuitEditor* pcEditor, const char* szKey, int32 x, int32 y)
{
	SFloat64Vec2	sPosition;

	sPosition.Init(x, y);
	pcEditor->PointerMoved(sPosition);
	AssertTrue(pcEditor->StartPlaceSubcircuit(szKey));
	pcEditor->ButtonPressed(sPosition);
	pcEditor->ButtonReleased(sPosition);
	pcEditor->StopEdit();
	return (CSubcircuitInstanceView*)pcEditor->GetCircuit()->GetComponent(pcEditor->GetCircuit()->NumComponents() - 1);
}


//////////////////////////////////////////////////////////////////////////
//
// Output/Boards/Inverter.xml: an "Inverter", its main circuit though it
// isn't the first, whose inverter is in a circuit of its own, "Cell".
//
//////////////////////////////////////////////////////////////////////////
static void SaveInverterFile(SEditorTest* psTest)
{
	Ptr<CCircuitEditor>			pEditor;
	CFileUtil					cFileUtil;
	CCircuitView*				pcCell;
	CCircuitView*				pcInverter;
	CSubcircuitInstanceView*	pcInstance;
	SInt32Vec2					sIn;
	SInt32Vec2					sOut;
	CPinView*					pcPin;

	cFileUtil.MakeDir("Output");
	cFileUtil.MakeDir("Output" _FS_ "Boards");
	pEditor = NewTestEditor(psTest);
	AddEditorInverterSubcircuit(&pEditor, &psTest->pFonts);
	pcCell = pEditor->GetCircuits()->Rename("Inverter", "Cell");
	pcInverter = pEditor->AddCircuit("Inverter");
	AssertTrue(pEditor->Simulate("Inverter"));
	pcInstance = PlaceTestInstance(&pEditor, "Cell", 0, 0);
	AssertPointer(pcCell, pcInstance->GetInstanceCircuitView());
	AssertString("", pcInstance->GetFile());
	sIn = pcInstance->GetPin("In")->pcPortView->GetGridPosition();
	sOut = pcInstance->GetPin("Out")->pcPortView->GetGridPosition();
	pcPin = NewMalloc<CPinView>();
	pcPin->Init(sIn.x - 8, sIn.y, ROT_East, "In", "LVC", false, 1, RADIX_Binary, &psTest->pFonts);
	pcPin->SetSubcircuitAppearance(PA_Left, PAN_Centre, 0, false, false);
	pcInverter->Add(pcPin);
	pcInverter->AddTrace(sIn.x - 8, sIn.y, sIn.x, sIn.y);
	pcPin = NewMalloc<CPinView>();
	pcPin->Init(sOut.x + 8, sOut.y, ROT_West, "Out", "LVC", false, 1, RADIX_Binary, &psTest->pFonts);
	pcPin->SetSubcircuitAppearance(PA_Right, PAN_Centre, 0, false, false);
	pcInverter->Add(pcPin);
	pcInverter->AddTrace(sOut.x, sOut.y, sOut.x + 8, sOut.y);
	pEditor->GetCircuits()->SetMain(pcInverter);
	AssertTrue(pEditor->Simulate("Inverter"));
	AssertTrue(pEditor->Save(INVERTER_FILE));
	KillTestEditor(pEditor);
}


//////////////////////////////////////////////////////////////////////////
//
// Output/Machine.xml: an included inverter, driven by an inverter whose
// input is grounded and driving a probe's wire, so its Out is low.
//
//////////////////////////////////////////////////////////////////////////
static void SaveMachineFile(SEditorTest* psTest)
{
	Ptr<CCircuitEditor>			pEditor;
	CCircuitView*				pcMain;
	CCircuitView*				pcInverter;
	CSubcircuitInstanceView*	pcInstance;
	SInt32Vec2					sIn;
	SInt32Vec2					sOut;
	CChars						szKey;

	pEditor = NewTestEditor(psTest);
	pcMain = pEditor->AddCircuit("Main");
	AssertTrue(pEditor->Simulate("Main"));
	pcInverter = pEditor->IncludeFile(INVERTER_FILE, "");
	AssertNotNull(pcInverter);
	AssertInt(0, (int)pEditor->GetCircuits()->GetMessages()->NumElements());
	szKey.Init();
	AssertString(MakeTestKey(&szKey, INVERTER_FILE, "Inverter"), pcInverter->GetKey());
	szKey.Kill();
	pcInstance = PlaceTestInstance(&pEditor, pcInverter->GetKey(), 0, 0);
	sIn = pcInstance->GetPin("In")->pcPortView->GetGridPosition();
	sOut = pcInstance->GetPin("Out")->pcPortView->GetGridPosition();
	AddTestInverter(pcMain, sIn.x - 20, sIn.y);
	pcMain->AddTrace(sIn.x - 18, sIn.y, sIn.x, sIn.y);
	AddTestInverter(pcMain, sOut.x + 21, sOut.y);
	pcMain->AddTrace(sOut.x, sOut.y, sOut.x + 20, sOut.y);
	AssertTrue(pEditor->Simulate("Main"));
	pEditor->PushUndo(false);
	AssertTrue(pEditor->Save(MACHINE_FILE));
	KillTestEditor(pEditor);
}


//////////////////////////////////////////////////////////////////////////
//
// Output/Boards/Double/Double.xml: a "Double" of two included inverters.
//
//////////////////////////////////////////////////////////////////////////
static void SaveDoubleFile(SEditorTest* psTest)
{
	Ptr<CCircuitEditor>	pEditor;
	CFileUtil			cFileUtil;
	CCircuitView*		pcInverter;

	cFileUtil.MakeDir("Output" _FS_ "Boards" _FS_ "Double");
	pEditor = NewTestEditor(psTest);
	pEditor->AddCircuit("Double");
	AssertTrue(pEditor->Simulate("Double"));
	pcInverter = pEditor->IncludeFile(INVERTER_FILE, "");
	PlaceTestInstance(&pEditor, pcInverter->GetKey(), 0, 0);
	PlaceTestInstance(&pEditor, pcInverter->GetKey(), 40, 0);
	AssertTrue(pEditor->Save(DOUBLE_FILE));
	KillTestEditor(pEditor);
}


static void KillTestFiles(void)
{
	CFileUtil	cFileUtil;

	cFileUtil.RemoveDir("Output");
}


//////////////////////////////////////////////////////////////////////////
//
// A project's text, to look in.
//
//////////////////////////////////////////////////////////////////////////
static void ReadTestFile(const char* szFilename, CChars* pszText)
{
	CTextFile	cFile;

	cFile.Init();
	AssertTrue(cFile.Read(szFilename));
	pszText->Init(cFile.Text());
	cFile.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A project includes another project's file: its main circuit, though not
// its first, is placed as a subcircuit, simulates with the circuit of its
// own that it uses, and is saved as the file's path from the project's
// folder and its pins, with none of the file's circuits.  The file's
// other circuits can't be placed or found by their names, so the project
// can have its own of the same name.  Loaded, it's all as it was.
//
//////////////////////////////////////////////////////////////////////////
void TestIncludedFileRoundTrip(void)
{
	SEditorTest					sTest;
	Ptr<CCircuitEditor>			pEditor;
	CCircuitViews*				pcCircuits;
	CSubcircuitInstanceView*	pcInstance;
	SProjectFile*				psFile;
	CChars						szText;
	CChars						szKey;
	SLogConfig					sLogConfig;

	sTest.Init(true);
	SaveInverterFile(&sTest);
	SaveMachineFile(&sTest);

	ReadTestFile(MACHINE_FILE, &szText);
	AssertTrue(szText.Contains("<Include file=\"Boards/Inverter.xml\"/>"));
	AssertTrue(szText.Contains("type=\"Inverter\" file=\"Boards/Inverter.xml\""));
	AssertTrue(szText.Contains("<Pin name=\"In\" alignment=\"left\" anchour=\"center\" weight=\"0\"/>"));
	AssertFalse(szText.Contains("Cell"));
	szText.Kill();

	pEditor = NewTestEditor(&sTest);
	AssertTrue(pEditor->Load(MACHINE_FILE));
	pcCircuits = pEditor->GetCircuits();
	AssertInt(0, (int)pcCircuits->GetMessages()->NumElements());
	AssertTrue(pcCircuits->AreFilesAsSaved());
	AssertSize(2, pcCircuits->NumFiles());
	AssertSize(3, pcCircuits->NumCircuits());
	AssertString("Main", pEditor->GetCircuit()->GetKey());
	szKey.Init();
	psFile = pcCircuits->GetFile((size)1);
	AssertFalse(psFile->bMissing);
	AssertNull(pcCircuits->Get("Inverter"));
	AssertNull(pcCircuits->Get("Cell"));
	AssertPointer(pcCircuits->GetMain(psFile), pcCircuits->Get(MakeTestKey(&szKey, INVERTER_FILE, "Inverter")));
	AssertString("Inverter", pcCircuits->GetMain(psFile)->GetTypeName());
	pcInstance = GetTestInstance(pEditor->GetCircuit(), 0);
	AssertPointer(pcCircuits->GetMain(psFile), pcInstance->GetInstanceCircuitView());
	AssertFalse(pcInstance->IsOutOfDate());
	AssertNull(pcInstance->GetKeptPins());

	//Its own circuits are private to it.
	AssertTrue(pcCircuits->CanPlace(pcCircuits->GetMain(psFile), pEditor->GetCircuit()));
	AssertFalse(pcCircuits->CanPlace(pcCircuits->Get(MakeTestKey(&szKey, INVERTER_FILE, "Cell")), pEditor->GetCircuit()));
	AssertFalse(pcCircuits->CanPlace(pEditor->GetCircuit(), pcCircuits->GetMain(psFile)));
	AssertNotNull(pEditor->AddCircuit("Cell"));
	AssertString("Cell", pcCircuits->Get((size)1)->GetKey());
	AssertTrue(pcCircuits->Get("Cell") != pcCircuits->Get(szKey.Text()));

	//The project can't be saved over a file it includes.
	gcLogger.GetConfig(&sLogConfig);
	gcLogger.SetSilent();
	AssertFalse(pEditor->Save(INVERTER_FILE));
	gcLogger.SetConfig(&sLogConfig);

	szKey.Kill();
	KillTestEditor(pEditor);
	KillTestFiles();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A signal goes in through an included subcircuit's pins, through the
// instance inside it, and out: floating in, it is what the inverters give
// in turn, and an edit and undo keep the included circuits.
//
//////////////////////////////////////////////////////////////////////////
void TestIncludedFileSignals(void)
{
	SEditorTest					sTest;
	CCircuitEditor*				pcEditor;
	CSubcircuitInstanceView*	pcInstance;
	CGroundView*				pcGround;
	SInt32Vec2					sIn;
	SInt32Vec2					sOut;

	sTest.Init(true);
	SaveInverterFile(&sTest);
	SaveMachineFile(&sTest);

	pcEditor = &sTest.pEditor;
	AssertTrue(pcEditor->Load(MACHINE_FILE));
	pcInstance = GetTestInstance(pcEditor->GetCircuit(), 0);
	sIn = pcInstance->GetPin("In")->pcPortView->GetGridPosition();
	sOut = pcInstance->GetPin("Out")->pcPortView->GetGridPosition();
	pcGround = NewMalloc<CGroundView>();
	pcGround->Init(sIn.x - 21, sIn.y, ROT_North, "");
	pcEditor->GetCircuit()->Add(pcGround);
	AssertTrue(pcEditor->Simulate("Main"));
	pcEditor->PushUndo(false);
	sTest.Run();
	AssertInt(TV_High, sTest.GetLevel(sIn.x, sIn.y));
	AssertInt(TV_Low, sTest.GetLevel(sOut.x, sOut.y));

	AssertTrue(pcEditor->Undo());
	AssertSize(2, pcEditor->GetCircuits()->NumFiles());
	AssertSize(3, pcEditor->GetCircuits()->NumCircuits());
	AssertTrue(pcEditor->Redo());
	pcInstance = GetTestInstance(pcEditor->GetCircuit(), 0);
	AssertPointer(pcEditor->GetCircuits()->GetMain(pcEditor->GetCircuits()->GetFile((size)1)), pcInstance->GetInstanceCircuitView());
	sTest.Run();
	AssertInt(TV_Low, sTest.GetLevel(sOut.x, sOut.y));

	KillTestFiles();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A file reached by two routes is loaded once, by its path from each file
// that includes it.  A file can't be made to include itself, straight or
// through another, or to include the project, and including one that does
// changes nothing.
//
//////////////////////////////////////////////////////////////////////////
void TestIncludedFileRoutes(void)
{
	SEditorTest				sTest;
	Ptr<CCircuitEditor>		pEditor;
	CChars					szText;
	CTextFile				cFile;
	CCircuitView*			pcDouble;
	CCircuitView*			pcInverter;
	SLogConfig				sLogConfig;

	sTest.Init(true);
	SaveInverterFile(&sTest);
	SaveDoubleFile(&sTest);
	ReadTestFile(DOUBLE_FILE, &szText);
	AssertTrue(szText.Contains("<Include file=\"../Inverter.xml\"/>"));
	szText.Kill();

	SaveMachineFile(&sTest);
	pEditor = NewTestEditor(&sTest);
	AssertTrue(pEditor->Load(MACHINE_FILE));
	pcDouble = pEditor->IncludeFile(DOUBLE_FILE, MACHINE_FILE);
	AssertNotNull(pcDouble);
	AssertSize(3, pEditor->GetCircuits()->NumFiles());
	AssertSize(4, pEditor->GetCircuits()->NumCircuits());
	pcInverter = pEditor->GetCircuits()->GetMain(pEditor->GetCircuits()->GetFile((size)1));
	AssertPointer(pcInverter, GetTestInstance(pcDouble, 1)->GetInstanceCircuitView());
	PlaceTestInstance(&pEditor, pcDouble->GetKey(), 0, 40);
	AssertTrue(pEditor->Save(MACHINE_FILE));

	//Double includes the inverter's file, so neither it nor the project can go in it.
	AssertFalse(pEditor->GetCircuits()->CanPlace(pcDouble, pcInverter));
	AssertTrue(pEditor->Simulate(pcInverter->GetKey()));
	AssertNull(pEditor->IncludeFile(DOUBLE_FILE, MACHINE_FILE));
	AssertInt(1, (int)pEditor->GetCircuits()->GetMessages()->NumElements());
	AssertTrue(pEditor->GetCircuits()->GetMessages()->Get(0)->EndsWith(", which includes it."));
	AssertNull(pEditor->IncludeFile(MACHINE_FILE, MACHINE_FILE));
	AssertString("A project can't include itself.", pEditor->GetCircuits()->GetMessages()->GetText(0));
	KillTestEditor(pEditor);

	pEditor = NewTestEditor(&sTest);
	AssertTrue(pEditor->Load(INVERTER_FILE));
	AssertNull(pEditor->IncludeFile(MACHINE_FILE, INVERTER_FILE));
	AssertSize(1, pEditor->GetCircuits()->NumFiles());
	AssertSize(2, pEditor->GetCircuits()->NumCircuits());
	AssertTrue(pEditor->GetCircuits()->GetMessages()->GetText(0)[0] != 0);
	AssertSize(1, pEditor->GetUndoStack()->NumSnapshots());

	//Made to all the same, it's refused as it's loaded.
	KillTestEditor(pEditor);
	ReadTestFile(INVERTER_FILE, &szText);
	szText.Replace("<Circuit type=\"Cell\">", "<Include file=\"Double/Double.xml\"/><Circuit type=\"Cell\">");
	cFile.Init(szText.Text());
	AssertTrue(cFile.Write(INVERTER_FILE));
	cFile.Kill();
	szText.Kill();
	gcLogger.GetConfig(&sLogConfig);
	gcLogger.SetSilent();
	AssertFalse(sTest.pEditor->Load(MACHINE_FILE));
	AssertFalse(sTest.pEditor->Load(INVERTER_FILE));
	gcLogger.SetConfig(&sLogConfig);

	KillTestFiles();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A file that isn't there leaves its instance's box, with the pins it was
// saved with and its wires on them, and says so.  Saved, the project still
// refers to the file, which isn't written; when the file is back it's as
// it was.  A file that isn't a circuit is the same.
//
//////////////////////////////////////////////////////////////////////////
void TestIncludedFileMissing(void)
{
	SEditorTest					sTest;
	Ptr<CCircuitEditor>			pEditor;
	CFileUtil					cFileUtil;
	CTextFile					cBad;
	CSubcircuitInstanceView*	pcInstance;
	SInt32Vec2					sIn;
	SProjectFile*				psFile;
	SLogConfig					sLogConfig;
	int							i;

	sTest.Init(true);
	SaveInverterFile(&sTest);
	SaveMachineFile(&sTest);
	pEditor = NewTestEditor(&sTest);
	AssertTrue(pEditor->Load(MACHINE_FILE));
	sIn = GetTestInstance(pEditor->GetCircuit(), 0)->GetPin("In")->pcPortView->GetGridPosition();
	KillTestEditor(pEditor);
	AssertTrue(cFileUtil.Rename(INVERTER_FILE, "Output" _FS_ "Away.xml"));

	for (i = 0; i < 2; i++)
	{
		pEditor = NewTestEditor(&sTest);
		gcLogger.GetConfig(&sLogConfig);
		gcLogger.SetSilent();
		AssertTrue(pEditor->Load(MACHINE_FILE));
		gcLogger.SetConfig(&sLogConfig);
		AssertInt(1, (int)pEditor->GetCircuits()->GetMessages()->NumElements());
		AssertTrue(pEditor->GetCircuits()->GetMessages()->Get(0)->EndsWith((i == 0) ? "Inverter.xml wasn't found: what is placed from it is empty until it is." : "Inverter.xml isn't a circuit that can be read: what is placed from it is empty until it is."));
		psFile = pEditor->GetCircuits()->GetFile((size)1);
		AssertTrue(psFile->bMissing);
		pcInstance = GetTestInstance(pEditor->GetCircuit(), 0);
		AssertString("Inverter", pcInstance->GetTypeName());
		AssertSize(2, pcInstance->NumPins());
		AssertTrue(sIn == pcInstance->GetPin("In")->pcPortView->GetGridPosition());
		AssertPointer(pcInstance->GetInstanceCircuitView(), pEditor->GetCircuits()->GetMain(psFile));
		AssertSize(2, pcInstance->GetInstanceCircuitView()->NumComponents());
		AssertTrue(pEditor->Save(MACHINE_FILE));
		AssertBool(i == 1, cFileUtil.Exists(INVERTER_FILE));
		KillTestEditor(pEditor);

		cBad.Init("Not XML");
		AssertTrue(cBad.Write(INVERTER_FILE));
		cBad.Kill();
	}

	AssertTrue(cFileUtil.Delete(INVERTER_FILE));
	AssertTrue(cFileUtil.Rename("Output" _FS_ "Away.xml", INVERTER_FILE));
	AssertTrue(sTest.pEditor->Load(MACHINE_FILE));
	AssertInt(0, (int)sTest.pEditor->GetCircuits()->GetMessages()->NumElements());
	pcInstance = GetTestInstance(sTest.pEditor->GetCircuit(), 0);
	AssertTrue(sIn == pcInstance->GetPin("In")->pcPortView->GetGridPosition());
	AssertSize(3, pcInstance->GetInstanceCircuitView()->NumComponents());

	KillTestFiles();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Counts the included files that Save would write, and those of them
// something else has written.
//
//////////////////////////////////////////////////////////////////////////
static void AssertChangedFiles(size uiChanged, size uiOnDisk, CCircuitEditor* pcEditor)
{
	CArrayProjectFilePtr	apsChanged;
	CArrayProjectFilePtr	apsOnDisk;

	apsChanged.Init();
	apsOnDisk.Init();
	pcEditor->GetChangedFiles(&apsChanged, &apsOnDisk);
	AssertSize(uiChanged, apsChanged.NumElements());
	AssertSize(uiOnDisk, apsOnDisk.NumElements());
	apsOnDisk.Kill();
	apsChanged.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// An included circuit changed is changed in its file when the project is
// saved, and a file that isn't changed isn't written.  Undoing past the
// save changes it again, back to what it was.  A file something else has
// written since isn't written unless Save is told to, nor counted if it
// isn't changed here.
//
//////////////////////////////////////////////////////////////////////////
void TestIncludedFileSave(void)
{
	SEditorTest				sTest;
	CCircuitEditor*			pcEditor;
	Ptr<CCircuitEditor>		pOther;
	CChars					szKey;
	uint64					uiBefore;
	uint64					uiAfter;

	sTest.Init(true);
	SaveInverterFile(&sTest);
	SaveMachineFile(&sTest);
	uiBefore = HashFileContents(INVERTER_FILE);
	pcEditor = &sTest.pEditor;
	AssertTrue(pcEditor->Load(MACHINE_FILE));
	AssertChangedFiles(0, 0, pcEditor);

	//Entered through the instance and changed: its file is what changes.
	AssertTrue(pcEditor->EnterInstance(GetTestInstance(pcEditor->GetCircuit(), 0)));
	AssertFalse(pcEditor->GetCircuit()->GetFile()->IsOwn());
	sTest.PointAt(0, 30);
	AssertTrue(pcEditor->StartPlaceComponent("Inverter"));
	sTest.Click(0, 30);
	pcEditor->StopEdit();
	AssertChangedFiles(1, 0, pcEditor);
	AssertTrue(HashFileContents(INVERTER_FILE) == uiBefore);
	AssertTrue(pcEditor->Save(MACHINE_FILE));
	uiAfter = HashFileContents(INVERTER_FILE);
	AssertFalse(uiAfter == uiBefore);
	AssertChangedFiles(0, 0, pcEditor);

	//Undone past the save, it's to be written again, and redone it's not.
	AssertTrue(pcEditor->Undo());
	AssertChangedFiles(1, 0, pcEditor);
	AssertTrue(pcEditor->Redo());
	AssertChangedFiles(0, 0, pcEditor);

	//A circuit made while in it is in its file; the project's own is only its circuit.
	AssertNotNull(pcEditor->NewCircuit("Cell 2"));
	szKey.Init();
	AssertNotNull(pcEditor->GetCircuits()->Get(MakeTestKey(&szKey, INVERTER_FILE, "Cell 2")));
	szKey.Kill();
	AssertTrue(pcEditor->Undo());

	//Something else writes the file.
	pOther = NewTestEditor(&sTest);
	AssertTrue(pOther->Load(INVERTER_FILE));
	AssertNotNull(pOther->AddCircuit("Other"));
	AssertTrue(pOther->Save(INVERTER_FILE));
	uiAfter = HashFileContents(INVERTER_FILE);
	AssertChangedFiles(0, 0, pcEditor);
	AssertTrue(pcEditor->Undo());
	AssertFalse(pcEditor->CanUndo());
	AssertTrue(pcEditor->EnterInstance(GetTestInstance(pcEditor->GetCircuit(), 0)));
	sTest.PointAt(0, 50);
	AssertTrue(pcEditor->StartPlaceComponent("Inverter"));
	sTest.Click(0, 50);
	pcEditor->StopEdit();
	AssertChangedFiles(1, 1, pcEditor);
	AssertTrue(pcEditor->Save(MACHINE_FILE));
	AssertTrue(HashFileContents(INVERTER_FILE) == uiAfter);
	AssertChangedFiles(1, 1, pcEditor);
	AssertTrue(pcEditor->Save(MACHINE_FILE, true));
	AssertFalse(HashFileContents(INVERTER_FILE) == uiAfter);
	AssertChangedFiles(0, 0, pcEditor);

	KillTestEditor(pOther);
	KillTestFiles();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A subcircuit renamed, and its pins made to need a wider box, in its own
// file: a project that includes it opens with its instance laid out again
// under the new name, its wires routed to where its pins are now.  A pin
// gone is said, its wire left where it was.  Only then is its saved
// simulation started afresh.
//
//////////////////////////////////////////////////////////////////////////
void TestIncludedFileChanged(void)
{
	SEditorTest					sTest;
	Ptr<CCircuitEditor>			pEditor;
	CCircuitView*				pcInverter;
	CSubcircuitInstanceView*	pcInstance;
	SInt32Vec2					sIn;
	SInt32Vec2					sOut;
	CPinView*					pcPin;
	CComponentView*				pcOld;
	CChars						szKey;
	int64						iTime;
	size						i;

	sTest.Init(true);
	SaveInverterFile(&sTest);
	SaveMachineFile(&sTest);
	AssertTrue(sTest.pEditor->Load(MACHINE_FILE));
	sTest.pEditor->GetSimulation()->RunToTime(1000);
	iTime = sTest.pEditor->GetSimulation()->GetTime();
	AssertTrue(iTime > 0);
	AssertTrue(sTest.pEditor->Save(MACHINE_FILE));
	pcInstance = GetTestInstance(sTest.pEditor->GetCircuit(), 0);
	sIn = pcInstance->GetPin("In")->pcPortView->GetGridPosition();
	sOut = pcInstance->GetPin("Out")->pcPortView->GetGridPosition();

	pEditor = NewTestEditor(&sTest);
	AssertTrue(pEditor->Load(MACHINE_FILE));
	AssertLong(iTime, pEditor->GetSimulation()->GetTime());
	KillTestEditor(pEditor);

	//Renamed: the instance follows, wider.
	pEditor = NewTestEditor(&sTest);
	AssertTrue(pEditor->Load(INVERTER_FILE));
	AssertTrue(pEditor->RenameCircuit("Inverter", "A Much Longer Not Gate"));
	AssertTrue(pEditor->Save(INVERTER_FILE));
	KillTestEditor(pEditor);
	AssertTrue(sTest.pEditor->Load(MACHINE_FILE));
	AssertInt(0, (int)sTest.pEditor->GetCircuits()->GetMessages()->NumElements());
	AssertFalse(sTest.pEditor->GetCircuits()->AreFilesAsSaved());
	AssertLong(0, sTest.pEditor->GetSimulation()->GetTime());
	pcInstance = GetTestInstance(sTest.pEditor->GetCircuit(), 0);
	AssertString("A Much Longer Not Gate", pcInstance->GetTypeName());
	AssertFalse(sIn == pcInstance->GetPin("In")->pcPortView->GetGridPosition());
	AssertFalse(sOut == pcInstance->GetPin("Out")->pcPortView->GetGridPosition());
	AssertNull(sTest.pEditor->GetCircuit()->GetTraceAt(sIn));
	AssertNotNull(sTest.pEditor->GetCircuit()->GetTraceAt(pcInstance->GetPin("In")->pcPortView->GetGridPosition()));
	AssertNotNull(sTest.pEditor->GetCircuit()->GetTraceAt(pcInstance->GetPin("Out")->pcPortView->GetGridPosition()));
	sIn = pcInstance->GetPin("In")->pcPortView->GetGridPosition();
	AssertTrue(sTest.pEditor->Save(MACHINE_FILE));

	//Left in the included file's Cell with its inverter selected, and Cell renamed there: it opens at its own circuit.
	szKey.Init();
	AssertTrue(sTest.pEditor->Simulate(MakeTestKey(&szKey, INVERTER_FILE, "Cell")));
	sTest.pEditor->SelectOnly(sTest.pEditor->GetCircuit()->GetComponent(0));
	AssertTrue(sTest.pEditor->Save(MACHINE_FILE));
	AssertTrue(sTest.pEditor->Load(MACHINE_FILE));
	AssertString(szKey.Text(), sTest.pEditor->GetCircuit()->GetKey());
	AssertNotNull(sTest.pEditor->GetSelection()->GetSingleComponent());
	szKey.Kill();
	pEditor = NewTestEditor(&sTest);
	AssertTrue(pEditor->Load(INVERTER_FILE));
	AssertTrue(pEditor->RenameCircuit("Cell", "Gate"));
	AssertTrue(pEditor->Save(INVERTER_FILE));
	KillTestEditor(pEditor);
	AssertTrue(sTest.pEditor->Load(MACHINE_FILE));
	AssertString("Main", sTest.pEditor->GetCircuit()->GetKey());
	AssertNull(sTest.pEditor->GetSelection()->GetSingleComponent());
	AssertInt(0, (int)sTest.pEditor->GetCircuits()->GetMessages()->NumElements());

	//Its In pin taken out and an Enable put in.
	pEditor = NewTestEditor(&sTest);
	AssertTrue(pEditor->Load(INVERTER_FILE));
	pcInverter = pEditor->GetCircuit();
	for (i = 0; StringCompare(pcInverter->GetComponent(i)->GetName(), "In") != 0; i++)
	{
	}
	pcOld = pcInverter->GetComponent(i);
	pcPin = NewMalloc<CPinView>();
	pcPin->Init(pcOld->GetPosition().x, pcOld->GetPosition().y, ROT_East, "Enable", "LVC", false, 1, RADIX_Binary, &sTest.pFonts);
	pcPin->SetSubcircuitAppearance(PA_Left, PAN_Centre, 0, false, false);
	AssertTrue(pcInverter->Replace(pcOld, pcPin));
	AssertTrue(pEditor->Simulate("A Much Longer Not Gate"));
	SafeKill(pcOld);
	AssertTrue(pEditor->Save(INVERTER_FILE));
	KillTestEditor(pEditor);
	AssertTrue(sTest.pEditor->Load(MACHINE_FILE));
	AssertInt(1, (int)sTest.pEditor->GetCircuits()->GetMessages()->NumElements());
	AssertString("Main: A Much Longer Not Gate has no pin In any more: its wires are left where they were.", sTest.pEditor->GetCircuits()->GetMessages()->GetText(0));
	pcInstance = GetTestInstance(sTest.pEditor->GetCircuit(), 0);
	AssertNull(pcInstance->GetPin("In"));
	AssertNotNull(pcInstance->GetPin("Enable"));
	AssertNotNull(sTest.pEditor->GetCircuit()->GetTraceAt(pcInstance->GetPin("Out")->pcPortView->GetGridPosition()));

	KillTestFiles();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A memory in an included file has its contents from that file's folder,
// not the project's.
//
//////////////////////////////////////////////////////////////////////////
void TestIncludedFilePaths(void)
{
	SEditorTest				sTest;
	Ptr<CCircuitEditor>		pEditor;
	CMemoryView*			pcMemory;
	CTextFile				cContents;
	SLogicBlockLayout		sLayout;
	CChars					szText;
	CChars					szPath;
	CCircuitView*			pcInverter;

	sTest.Init(true);
	SaveInverterFile(&sTest);
	cContents.Init("Contents");
	AssertTrue(cContents.Write("Output" _FS_ "Boards" _FS_ "Flash.bin"));
	cContents.Kill();
	pEditor = NewTestEditor(&sTest);
	AssertTrue(pEditor->Load(INVERTER_FILE));
	sTest.PointAt(0, 0);
	GetFullPath(&szPath, "Output" _FS_ "Boards" _FS_ "Flash.bin");
	sLayout.Init();
	pcMemory = NewMalloc<CMemoryView>();
	pcMemory->Init(0, 60, ROT_East, "IC1", "LVC", false, "SST39VF010-70-4I-NHE", szPath.Text(), &sLayout);
	pEditor->GetCircuit()->Add(pcMemory);
	AssertTrue(pEditor->Save(INVERTER_FILE));
	KillTestEditor(pEditor);
	SaveMachineFile(&sTest);

	pEditor = NewTestEditor(&sTest);
	AssertTrue(pEditor->Load(MACHINE_FILE));
	pcInverter = GetTestInstance(pEditor->GetCircuit(), 0)->GetInstanceCircuitView();
	pcMemory = (CMemoryView*)pcInverter->GetComponent(pcInverter->NumComponents() - 1);
	AssertString(szPath.Text(), pcMemory->GetContents());
	AssertChangedFiles(0, 0, &pEditor);
	AssertTrue(pEditor->Save("Output" _FS_ "Boards" _FS_ "Machine 2.xml"));
	AssertChangedFiles(0, 0, &pEditor);
	ReadTestFile("Output" _FS_ "Boards" _FS_ "Machine 2.xml", &szText);
	AssertTrue(szText.Contains("<Include file=\"Inverter.xml\"/>"));
	szText.Kill();
	ReadTestFile(INVERTER_FILE, &szText);
	AssertTrue(szText.Contains("contents=\"Flash.bin\""));
	szText.Kill();
	KillTestEditor(pEditor);

	szPath.Kill();
	KillTestFiles();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Moved to a file of its own, a subcircuit takes those it uses with it,
// and a copy of one that something else in the project uses too.  The
// project includes the file, which Save writes, and simulates on from
// where it was.  Undo brings them back, to where they were edited.  The
// file opens on its own.  What can't be moved says why.
//
//////////////////////////////////////////////////////////////////////////
void TestIncludedFileMoved(void)
{
	SEditorTest				sTest;
	Ptr<CCircuitEditor>		pEditor;
	CCircuitEditor*			pcEditor;
	CCircuitViews*			pcCircuits;
	CCircuitView*			pcBoard;
	CChars					szReason;
	CChars					szKey;
	CChars					szText;
	CFileUtil				cFileUtil;
	SLogConfig				sLogConfig;
	int64					iTime;

	sTest.Init(true);
	cFileUtil.MakeDir("Output");
	pcEditor = &sTest.pEditor;
	AssertNotNull(pcEditor->AddCircuit("Main"));
	AssertTrue(pcEditor->Simulate("Main"));
	AddEditorInverterSubcircuit(pcEditor, &sTest.pFonts);
	AssertTrue(pcEditor->RenameCircuit("Inverter", "Shared"));
	AssertNotNull(pcEditor->NewCircuit("Cell"));
	PlaceTestInstance(pcEditor, "Shared", 0, 0);
	AssertNotNull(pcEditor->NewCircuit("Board"));
	PlaceTestInstance(pcEditor, "Cell", 0, 0);
	PlaceTestInstance(pcEditor, "Shared", 40, 0);
	AssertTrue(pcEditor->Simulate("Main"));
	PlaceTestInstance(pcEditor, "Board", 0, 0);
	PlaceTestInstance(pcEditor, "Shared", 0, 40);
	pcEditor->GetSimulation()->RunToTime(1000);
	iTime = pcEditor->GetSimulation()->GetTime();
	pcCircuits = pcEditor->GetCircuits();
	AssertSize(4, pcCircuits->NumCircuits());

	szReason.Init();
	AssertFalse(pcCircuits->CanMoveToFile("Gone", INVERTER_FILE, "", &szReason));
	AssertString("There is no subcircuit called Gone.", szReason.Text());
	szReason.Clear();
	AssertFalse(pcCircuits->CanMoveToFile("Main", INVERTER_FILE, "", &szReason));
	AssertString("Main is the project's main circuit, which stays in its file.", szReason.Text());
	szReason.Clear();
	AssertFalse(pcCircuits->CanMoveToFile("Board", MACHINE_FILE, MACHINE_FILE, &szReason));
	AssertString("That file is one of the project's already.", szReason.Text());
	szReason.Clear();
	AssertTrue(pcCircuits->CanMoveToFile("Board", DOUBLE_FILE, MACHINE_FILE, &szReason));
	AssertString("", szReason.Text());

	pcBoard = pcEditor->MoveCircuitToFile("Board", DOUBLE_FILE);
	pcCircuits = pcEditor->GetCircuits();
	szKey.Init();
	AssertString(MakeTestKey(&szKey, DOUBLE_FILE, "Board"), pcBoard->GetKey());
	AssertSize(2, pcCircuits->NumFiles());
	AssertSize(5, pcCircuits->NumCircuits());
	AssertNotNull(pcCircuits->Get("Main"));
	AssertNotNull(pcCircuits->Get("Shared"));
	AssertNull(pcCircuits->Get("Cell"));
	AssertPointer(pcBoard, GetTestInstance(pcCircuits->Get("Main"), 0)->GetInstanceCircuitView());
	AssertPointer(pcCircuits->Get("Shared"), GetTestInstance(pcCircuits->Get("Main"), 1)->GetInstanceCircuitView());
	AssertString(MakeTestKey(&szKey, DOUBLE_FILE, "Shared"), GetTestInstance(pcBoard, 1)->GetInstanceCircuitView()->GetKey());
	AssertString("", GetTestInstance(pcBoard, 1)->GetFile());
	AssertPointer(pcCircuits->Get(szKey.Text()), GetTestInstance(GetTestInstance(pcBoard, 0)->GetInstanceCircuitView(), 0)->GetInstanceCircuitView());
	AssertLong(iTime, pcEditor->GetSimulation()->GetTime());
	AssertFalse(pcCircuits->CanMoveToFile(pcBoard->GetKey(), INVERTER_FILE, "", &szReason));
	AssertString("Board is in a file of its own already.", szReason.Text());
	szReason.Kill();

	//Its folder isn't there until it's saved.
	AssertFalse(cFileUtil.Exists(DOUBLE_FILE));
	AssertChangedFiles(1, 0, pcEditor);
	AssertTrue(pcEditor->Save(MACHINE_FILE));
	AssertChangedFiles(0, 0, pcEditor);
	ReadTestFile(MACHINE_FILE, &szText);
	AssertTrue(szText.Contains("<Include file=\"Boards/Double/Double.xml\"/>"));
	AssertFalse(szText.Contains("Cell"));
	szText.Kill();
	pEditor = NewTestEditor(&sTest);
	AssertTrue(pEditor->Load(DOUBLE_FILE));
	AssertString("Board", pEditor->GetCircuit()->GetKey());
	AssertSize(3, pEditor->GetCircuits()->NumCircuits());
	KillTestEditor(pEditor);

	//Changed in its own file, undone back into the project's and redone out of it.
	AssertTrue(pcEditor->EnterInstance(GetTestInstance(pcEditor->GetCircuit(), 0)));
	PlaceTestInstance(pcEditor, MakeTestKey(&szKey, DOUBLE_FILE, "Cell"), 0, 80);
	AssertTrue(pcEditor->Undo());
	AssertString(MakeTestKey(&szKey, DOUBLE_FILE, "Board"), pcEditor->GetCircuit()->GetKey());
	AssertTrue(pcEditor->Undo());
	AssertSize(1, pcEditor->GetCircuits()->NumFiles());
	AssertSize(4, pcEditor->GetCircuits()->NumCircuits());
	AssertTrue(pcEditor->Redo());
	AssertSize(2, pcEditor->GetCircuits()->NumFiles());
	AssertNotNull(pcEditor->GetCircuits()->Get(szKey.Text()));

	//No fault in what the editor can't do.
	gcLogger.GetConfig(&sLogConfig);
	gcLogger.SetSilent();
	AssertNull(pcEditor->MoveCircuitToFile("Gone", INVERTER_FILE));
	gcLogger.SetConfig(&sLogConfig);

	szKey.Kill();
	KillTestFiles();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Circuits keep their places after a change to their keys: the same key,
// a circuit moved to another file, one renamed, and one that's gone.
//
//////////////////////////////////////////////////////////////////////////
void TestIncludedFileFollowKey(void)
{
	CCircuitViews	cCircuits;
	CArrayChars		aszBefore;

	cCircuits.Init();
	cCircuits.Add("Main");
	cCircuits.Add("Board");
	aszBefore.Init();
	aszBefore.Add("Main");
	aszBefore.Add("Gate");
	AssertString("Main", cCircuits.FollowKey(&aszBefore, "Main"));
	AssertString("Board", cCircuits.FollowKey(&aszBefore, "Gate"));
	AssertNull(cCircuits.FollowKey(&aszBefore, "Other"));
	aszBefore.Get(1)->Set("/Boards/Board.xml|Board");
	AssertString("Board", cCircuits.FollowKey(&aszBefore, "/Boards/Board.xml|Board"));
	aszBefore.Add("Gate");
	AssertNull(cCircuits.FollowKey(&aszBefore, "Gate"));
	aszBefore.Kill();
	cCircuits.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A file the project no longer includes takes its instances with it, wherever
// they are in the project's circuits, and the files only it included; one
// that another file includes too stays.  Undo brings them back.  What was
// edited in it, the project's main circuit is instead.
//
//////////////////////////////////////////////////////////////////////////
void TestIncludedFileRemoved(void)
{
	SEditorTest				sTest;
	CCircuitEditor*			pcEditor;
	CCircuitViews*			pcCircuits;
	CChars					szInverter;
	CChars					szDouble;
	CChars					szText;

	sTest.Init(true);
	SaveInverterFile(&sTest);
	SaveDoubleFile(&sTest);
	SaveMachineFile(&sTest);
	szInverter.Init();
	MakeTestKey(&szInverter, INVERTER_FILE, "Inverter");
	szDouble.Init();
	MakeTestKey(&szDouble, DOUBLE_FILE, "Double");
	pcEditor = &sTest.pEditor;
	AssertTrue(pcEditor->Load(MACHINE_FILE));
	AssertNotNull(pcEditor->IncludeFile(DOUBLE_FILE, MACHINE_FILE));
	AssertTrue(pcEditor->Simulate("Main"));
	PlaceTestInstance(pcEditor, szDouble.Text(), 0, 40);
	pcEditor->AddCircuit("Other");
	AssertTrue(pcEditor->Simulate("Other"));
	PlaceTestInstance(pcEditor, szInverter.Text(), 0, 0);
	AssertTrue(pcEditor->Simulate("Main"));
	pcEditor->PushUndo(false);
	sTest.Run();

	AssertFalse(pcEditor->RemoveInclude("Main"));
	AssertFalse(pcEditor->RemoveInclude("Toaster"));
	AssertTrue(pcEditor->EnterInstance(GetTestInstance(pcEditor->GetCircuit(), 0)));
	AssertTrue(pcEditor->RemoveInclude(szInverter.Text()));
	pcCircuits = pcEditor->GetCircuits();
	AssertString("Main", pcEditor->GetCircuit()->GetTypeName());
	AssertFalse(pcEditor->IsInInstance());
	AssertPointer(pcCircuits->Get(szDouble.Text()), GetTestInstance(pcEditor->GetCircuit(), 0)->GetInstanceCircuitView());
	AssertNull(GetTestInstance(pcEditor->GetCircuit(), 1));
	AssertNull(GetTestInstance(pcCircuits->Get("Other"), 0));
	AssertSize(3, pcCircuits->NumFiles());
	AssertNotNull(GetTestInstance(pcCircuits->Get(szDouble.Text()), 1));
	AssertFalse(pcCircuits->CanRemoveInclude(pcCircuits->Get(szInverter.Text())->GetFile()));
	AssertTrue(pcCircuits->CanRemoveInclude(pcCircuits->Get(szDouble.Text())->GetFile()));
	sTest.Run();

	AssertTrue(pcEditor->Undo());
	pcCircuits = pcEditor->GetCircuits();
	AssertNotNull(GetTestInstance(pcCircuits->Get("Main"), 1));
	AssertNotNull(GetTestInstance(pcCircuits->Get("Other"), 0));
	AssertTrue(pcEditor->Redo());

	AssertTrue(pcEditor->Simulate(szInverter.Text()));
	AssertTrue(pcEditor->RemoveInclude(szDouble.Text()));
	pcCircuits = pcEditor->GetCircuits();
	AssertString("Main", pcEditor->GetCircuit()->GetTypeName());
	AssertSize(1, pcCircuits->NumFiles());
	AssertSize(2, pcCircuits->NumCircuits());
	AssertNull(GetTestInstance(pcEditor->GetCircuit(), 0));
	sTest.Run();

	//One nothing is an instance of stays until the project is loaded again.
	AssertNotNull(pcEditor->IncludeFile(DOUBLE_FILE, MACHINE_FILE));
	AssertSize(3, pcEditor->GetCircuits()->NumFiles());
	AssertTrue(pcEditor->Save(MACHINE_FILE));
	ReadTestFile(MACHINE_FILE, &szText);
	AssertFalse(szText.Contains("<Include"));
	szText.Kill();
	AssertTrue(pcEditor->Load(MACHINE_FILE));
	AssertTrue(pcEditor->GetCircuits()->AreFilesAsSaved());
	AssertSize(1, pcEditor->GetCircuits()->NumFiles());

	szDouble.Kill();
	szInverter.Kill();
	KillTestFiles();
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestIncludedFiles(void)
{
	BeginTests();
	DataIOInit();
	DataMemoryInit();

	TestIncludedFileRoundTrip();
	TestIncludedFileSignals();
	TestIncludedFileRoutes();
	TestIncludedFileMissing();
	TestIncludedFileSave();
	TestIncludedFileChanged();
	TestIncludedFilePaths();
	TestIncludedFileMoved();
	TestIncludedFileFollowKey();
	TestIncludedFileRemoved();

	DataMemoryKill();
	DataIOKill();
	TestStatistics();
}
