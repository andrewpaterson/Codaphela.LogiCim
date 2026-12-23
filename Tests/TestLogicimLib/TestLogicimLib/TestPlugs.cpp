#include "BaseLib/GlobalDataTypesIO.h"
#include "BaseLib/DataMemory.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/Logger.h"
#include "StandardLib/Objects.h"
#include "MicroprocessorLib/CircuitSimulation.h"
#include "LogicimLib/BoardConnectors.h"
#include "LogicimLib/BufferView.h"
#include "LogicimLib/CircuitEditor.h"
#include "LogicimLib/CircuitViews.h"
#include "LogicimLib/PlugView.h"
#include "LogicimLib/ProjectFile.h"
#include "LogicimLib/PowerSourceView.h"
#include "LogicimLib/SubcircuitInstanceView.h"
#include "TestLib/Assert.h"
#include "TestEditor.h"


#define CARD_FILE		"Output" _FS_ "Plugs" _FS_ "Card.xml"
#define MOTHER_FILE		"Output" _FS_ "Plugs" _FS_ "Mother.xml"
#define MACHINE_FILE	"Output" _FS_ "Plugs" _FS_ "Machine.xml"


void AssertRenderedCircuit(CCircuitView* pcCircuit, CCircuitColours* pcColours, int32 iWidth, int32 iHeight, float64 fZoom, CViewPath* pcViewPath, CCircuitSimulation* pcSimulation, bool bGrid, const char* szName, CCircuitFonts* pcFonts);


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static CComponentView* FindNamed(CCircuitView* pcCircuit, const char* szName)
{
	size	i;

	for (i = 0; i < pcCircuit->NumComponents(); i++)
	{
		if (StringCompare(pcCircuit->GetComponent(i)->GetName(), szName) == 0)
		{
			return pcCircuit->GetComponent(i);
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Where the pin of the socket in the circuit is.
//
//////////////////////////////////////////////////////////////////////////
static SInt32Vec2 GetSlotPin(CCircuitView* pcCircuit, const char* szSlot, const char* szPin)
{
	return ((CSubcircuitInstanceView*)FindNamed(pcCircuit, szSlot))->GetPin(szPin)->pcPortView->GetGridPosition();
}


//////////////////////////////////////////////////////////////////////////
//
// A pin shown on the left of an instance.
//
//////////////////////////////////////////////////////////////////////////
static CPinView* AddPlugPin(CCircuitView* pcCircuit, int32 x, int32 y, ERotation eRotation, const char* szName, int32 iWeight, CCircuitFonts* pcFonts)
{
	CPinView*	pcPin;

	pcPin = NewMalloc<CPinView>();
	pcPin->Init(x, y, eRotation, szName, "LVC", false, 1, RADIX_Binary, pcFonts);
	pcPin->SetSubcircuitAppearance(PA_Left, PAN_Centre, iWeight, false, false);
	pcCircuit->Add(pcPin);
	return pcPin;
}


//////////////////////////////////////////////////////////////////////////
//
// A new project's editor, with the circuit szTypeName.
//
//////////////////////////////////////////////////////////////////////////
static Ptr<CCircuitEditor> NewPlugEditor(SEditorTest* psTest, const char* szTypeName)
{
	Ptr<CCircuitEditor>	pEditor;

	pEditor = OTMallocHeldByRoot<CCircuitEditor>(&psTest->cFamilies, psTest->pFonts);
	pEditor->AddCircuit(szTypeName);
	AssertTrue(pEditor->Simulate(szTypeName));
	return pEditor;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void KillPlugEditor(Ptr<CCircuitEditor>& pEditor)
{
	ORoot()->Remove(pEditor);
	pEditor = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static CSubcircuitInstanceView* AddPlugInstance(CCircuitEditor* pcEditor, CCircuitView* pcSubcircuit, const char* szName, int32 x, int32 y)
{
	CSubcircuitInstanceView*	pcInstance;

	pcInstance = NewMalloc<CSubcircuitInstanceView>();
	pcInstance->Init(x, y, ROT_East, szName, "", pcSubcircuit, pcEditor->GetFonts());
	pcEditor->GetCircuit()->Add(pcInstance);
	pcEditor->GetCircuits()->SetInstanceFile(pcInstance, pcEditor->GetCircuit());
	return pcInstance;
}


//////////////////////////////////////////////////////////////////////////
//
// Output/Plugs/Card.xml: an inverter from pin 1 of the connector J1 to pin
// 2.  Its pin 3 is on a supply.
//
//////////////////////////////////////////////////////////////////////////
static void SaveCardFile(SEditorTest* psTest)
{
	Ptr<CCircuitEditor>	pEditor;
	CCircuitView*		pcCard;
	CCircuitConnector*	pcConnector;
	SFloat64Vec2		sPlace;

	pEditor = NewPlugEditor(psTest, "Card");
	pcCard = pEditor->GetCircuit();
	AddPlugPin(pcCard, -8, 3, ROT_East, "In", 0, &psTest->pFonts)->AddConnectorPin("J1", "1");
	pcCard->AddTrace(-8, 3, -4, 3);
	AddTestInverter(pcCard, -3, 3);
	pcCard->AddTrace(-1, 3, 3, 3);
	AddPlugPin(pcCard, 3, 3, ROT_West, "Out", 1, &psTest->pFonts)->AddConnectorPin("J1", "2");
	GetFullPath(&pEditor->GetCircuits()->GetOwnFile()->sSource.szSchematic, "Output" _FS_ "Card.kicad_sch");
	pcConnector = pEditor->GetCircuits()->GetOwnFile()->sSource.AddConnector("J1", 3);
	sPlace.Init(0, 0);
	pcConnector->AddPlace("1", &sPlace);
	pcConnector->AddPlace("2", &sPlace);
	pcConnector->AddPlace("3", &sPlace);
	AssertTrue(pEditor->Save(CARD_FILE));
	KillPlugEditor(pEditor);
}


//////////////////////////////////////////////////////////////////////////
//
// Output/Plugs/Mother.xml: two sockets, SLOT1 with its pin 1 on ground and
// SLOT2, their pins 2 wired to (-20, their y).
//
//////////////////////////////////////////////////////////////////////////
static void SaveMotherFile(SEditorTest* psTest)
{
	Ptr<CCircuitEditor>			pEditor;
	CCircuitView*				pcEdge;
	CSubcircuitInstanceView*	pcSlot;
	CGroundView*				pcGround;
	SInt32Vec2					sPin;
	int							i;

	pEditor = NewPlugEditor(psTest, "Mother");
	pcEdge = pEditor->GetCircuits()->Add("Edge");
	AddPlugPin(pcEdge, 0, 0, ROT_East, "1", 0, &psTest->pFonts);
	AddPlugPin(pcEdge, 0, 3, ROT_East, "2", 1, &psTest->pFonts);
	AddPlugPin(pcEdge, 0, 6, ROT_East, "3", 2, &psTest->pFonts);
	for (i = 0; i < 2; i++)
	{
		pcSlot = AddPlugInstance(&pEditor, pcEdge, (i == 0) ? "SLOT1" : "SLOT2", 0, 20 * i);
		sPin = pcSlot->GetPin("1")->pcPortView->GetGridPosition();
		pEditor->GetCircuit()->AddTrace(-20, sPin.y, sPin.x, sPin.y);
		sPin = pcSlot->GetPin("2")->pcPortView->GetGridPosition();
		pEditor->GetCircuit()->AddTrace(-20, sPin.y, sPin.x, sPin.y);
	}
	sPin = GetSlotPin(pEditor->GetCircuit(), "SLOT1", "1");
	pcGround = NewMalloc<CGroundView>();
	pcGround->Init(-20, sPin.y, ROT_North, "");
	pEditor->GetCircuit()->Add(pcGround);
	AssertTrue(pEditor->Save(MOTHER_FILE));
	KillPlugEditor(pEditor);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static CPlugView* AddPlug(CCircuitEditor* pcEditor, int32 x, int32 y, const char* szBoard1, const char* szConnector1, const char* szBoard2, const char* szConnector2)
{
	SPlugEnd	asEnds[NUM_PLUG_ENDS];
	CPlugView*	pcPlug;

	asEnds[0].Init(szBoard1, szConnector1);
	asEnds[1].Init(szBoard2, szConnector2);
	pcPlug = NewMalloc<CPlugView>();
	pcPlug->Init(x, y, ROT_East, "", asEnds, pcEditor->GetFonts());
	pcEditor->GetCircuit()->Add(pcPlug);
	asEnds[0].Kill();
	asEnds[1].Kill();
	return pcPlug;
}


//////////////////////////////////////////////////////////////////////////
//
// A machine of a Mother and a Card.
//
//////////////////////////////////////////////////////////////////////////
static void MakeMachine(SEditorTest* psTest)
{
	CFileUtil		cFileUtil;
	CCircuitView*	pcCard;
	CCircuitView*	pcMother;

	cFileUtil.MakeDir("Output");
	cFileUtil.MakeDir("Output" _FS_ "Plugs");
	SaveCardFile(psTest);
	SaveMotherFile(psTest);
	psTest->pEditor->AddCircuit("Machine");
	AssertTrue(psTest->pEditor->Simulate("Machine"));
	pcCard = psTest->pEditor->IncludeFile(CARD_FILE, MACHINE_FILE);
	pcMother = psTest->pEditor->IncludeFile(MOTHER_FILE, MACHINE_FILE);
	AddPlugInstance(&psTest->pEditor, pcMother, "Mother", 0, 0);
	AddPlugInstance(&psTest->pEditor, pcCard, "Card", 60, 0);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void KillPlugTest(SEditorTest* psTest)
{
	CFileUtil	cFileUtil;

	psTest->Kill();
	cFileUtil.RemoveDir("Output");
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static CPlugView* FindPlug(CCircuitView* pcCircuit)
{
	size	i;

	for (i = 0; i < pcCircuit->NumComponents(); i++)
	{
		if (pcCircuit->GetComponent(i)->GetPlugView() != NULL)
		{
			return pcCircuit->GetComponent(i)->GetPlugView();
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The level of the wire from the pin of the socket on the Mother in the
// machine, seen by entering it.
//
//////////////////////////////////////////////////////////////////////////
static int GetSlotLevel(SEditorTest* psTest, const char* szSlot, const char* szPin)
{
	int			iLevel;
	SInt32Vec2	sPin;

	psTest->Run();
	AssertTrue(psTest->pEditor->EnterInstance(FindNamed(psTest->pEditor->GetCircuit(), "Mother")));
	sPin = GetSlotPin(psTest->pEditor->GetCircuit(), szSlot, szPin);
	iLevel = psTest->GetLevel(-20, sPin.y);
	AssertTrue(psTest->pEditor->LeaveInstance());
	return iLevel;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void AssertPlugFault(const char* szExpected, CPlugView* pcPlug, CCircuitView* pcCircuit)
{
	CChars	sz;

	sz.Init();
	AssertBool(szExpected[0] != '\0', pcPlug->AppendFault(pcCircuit, &sz));
	AssertString(szExpected, sz.Text());
	sz.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A plug joins the pins of the card's connector to those of the same numbers
// of a socket inside the other board, and nothing else.  Taken away, the
// pins are apart again, and it all comes back with undo and from a file.
//
//////////////////////////////////////////////////////////////////////////
void TestPlugSignals(void)
{
	SEditorTest				sTest;
	CPlugView*				pcPlug;

	sTest.Init(true);
	MakeMachine(&sTest);
	AssertTrue(sTest.pEditor->Simulate("Machine"));
	AssertInt(TV_Low, GetSlotLevel(&sTest, "SLOT1", "1"));
	AssertInt(TV_Unsettled, GetSlotLevel(&sTest, "SLOT1", "2"));

	pcPlug = AddPlug(&sTest.pEditor, 30, 20, "Card", "J1", "Mother", "SLOT1");
	AssertPlugFault("", pcPlug, sTest.pEditor->GetCircuit());
	AssertTrue(sTest.pEditor->Simulate("Machine"));
	sTest.pEditor->PushUndo(false);
	AssertInt(TV_Low, GetSlotLevel(&sTest, "SLOT1", "1"));
	AssertInt(TV_High, GetSlotLevel(&sTest, "SLOT1", "2"));
	AssertInt(TV_Unsettled, GetSlotLevel(&sTest, "SLOT2", "1"));
	AssertInt(TV_Unsettled, GetSlotLevel(&sTest, "SLOT2", "2"));

	sTest.pEditor->SelectOnly(pcPlug);
	AssertTrue(sTest.pEditor->Delete());
	AssertNull(FindPlug(sTest.pEditor->GetCircuit()));
	AssertInt(TV_Unsettled, GetSlotLevel(&sTest, "SLOT1", "2"));
	AssertTrue(sTest.pEditor->Undo());
	AssertInt(TV_High, GetSlotLevel(&sTest, "SLOT1", "2"));

	AssertTrue(sTest.pEditor->Save(MACHINE_FILE));
	AssertTrue(sTest.pEditor->Load(MACHINE_FILE));
	AssertSize(0, sTest.pEditor->GetCircuits()->GetMessages()->NumElements());
	pcPlug = FindPlug(sTest.pEditor->GetCircuit());
	AssertString("Card", pcPlug->GetEnd(0)->szBoard.Text());
	AssertString("J1", pcPlug->GetEnd(0)->szConnector.Text());
	AssertString("Mother", pcPlug->GetEnd(1)->szBoard.Text());
	AssertString("SLOT1", pcPlug->GetEnd(1)->szConnector.Text());
	AssertInt(TV_High, GetSlotLevel(&sTest, "SLOT1", "2"));

	KillPlugTest(&sTest);
}


//////////////////////////////////////////////////////////////////////////
//
// A plug's properties offer every connector and socket of the boards beside
// it.  One just placed is between nothing until they're chosen.
//
//////////////////////////////////////////////////////////////////////////
void TestPlugProperties(void)
{
	SEditorTest				sTest;
	CComponentProperties	cProperties;
	CComponentView*			pcPlug;
	SComponentProperty*		psFrom;

	sTest.Init(true);
	MakeMachine(&sTest);
	AssertTrue(sTest.pEditor->Simulate("Machine"));
	sTest.PointAt(30, 20);
	AssertTrue(sTest.pEditor->StartPlaceComponent("Plug"));
	sTest.Click(30, 20);
	sTest.pEditor->StopEdit();
	pcPlug = FindPlug(sTest.pEditor->GetCircuit());
	AssertPlugFault("there's no board", pcPlug->GetPlugView(), sTest.pEditor->GetCircuit());

	cProperties.Init();
	sTest.pEditor->GetProperties(pcPlug, &cProperties);
	psFrom = cProperties.Get("from");
	AssertSize(4, psFrom->aszChoices.NumElements());
	AssertString("Mother: SLOT1", psFrom->aszChoices.GetText(0));
	AssertString("Mother: SLOT2", psFrom->aszChoices.GetText(1));
	AssertString("Card: J1", psFrom->aszChoices.GetText(2));
	AssertString(": ", psFrom->aszChoices.GetText(3));
	AssertTrue(cProperties.SetValue("from", "Mother: SLOT2"));
	AssertTrue(cProperties.SetValue("to", "Card: J1"));
	pcPlug = sTest.pEditor->SetProperties(pcPlug, &cProperties, ROT_East, false);
	cProperties.Kill();
	AssertNotNull(pcPlug);
	AssertPlugFault("", pcPlug->GetPlugView(), sTest.pEditor->GetCircuit());
	AssertString("SLOT2", pcPlug->GetPlugView()->GetEnd(0)->szConnector.Text());
	sTest.Run();

	KillPlugTest(&sTest);
}


//////////////////////////////////////////////////////////////////////////
//
// Why a plug doesn't fit, and that loading the project says so.
//
//////////////////////////////////////////////////////////////////////////
void TestPlugFaults(void)
{
	SEditorTest			sTest;
	CPlugView*			pcPlug;
	CCircuitView*		pcMachine;
	CCircuitConnector*	pcConnector;
	SFloat64Vec2		sPlace;
	CArrayConnectorPin	asPins;

	sTest.Init(true);
	MakeMachine(&sTest);
	pcMachine = sTest.pEditor->GetCircuit();
	pcPlug = AddPlug(&sTest.pEditor, 30, 20, "Card", "J1", "Mother", "SLOT3");
	AssertPlugFault("Mother has no connector SLOT3", pcPlug, pcMachine);
	AssertTrue(sTest.pEditor->Simulate("Machine"));
	AssertTrue(sTest.pEditor->Save(MACHINE_FILE));
	AssertTrue(sTest.pEditor->Load(MACHINE_FILE));
	AssertSize(1, sTest.pEditor->GetCircuits()->GetMessages()->NumElements());
	AssertString("The plug from Card: J1 to Mother: SLOT3 doesn't fit: Mother has no connector SLOT3.", sTest.pEditor->GetCircuits()->GetMessages()->GetText(0));

	pcMachine = sTest.pEditor->GetCircuit();
	pcPlug = FindPlug(pcMachine);
	pcPlug->GetEnd(1)->szBoard.Set("Father");
	AssertPlugFault("there's no Father", pcPlug, pcMachine);
	pcPlug->GetEnd(1)->szBoard.Set("Mother");
	pcPlug->GetEnd(1)->szConnector.Set("SLOT1");
	AssertPlugFault("", pcPlug, pcMachine);

	pcConnector = pcPlug->FindBoard(pcMachine, 0)->GetInstanceCircuitView()->GetFile()->sSource.GetConnector("J1");
	sPlace.Init(0, 0);
	pcConnector->AddPlace("4", &sPlace);
	AssertPlugFault("Mother: SLOT1 has no pin 4", pcPlug, pcMachine);

	//Pin 3 is on a supply, so there's no circuit pin for it.
	asPins.Init();
	AssertTrue(GetConnectorPins(pcPlug->FindBoard(pcMachine, 0)->GetInstanceCircuitView(), "J1", &asPins));
	AssertSize(4, asPins.NumElements());
	AssertString("2", asPins.Get(1)->szNumber.Text());
	AssertString("Out", asPins.Get(1)->pcPin->GetName());
	AssertNull(asPins.Get(1)->pcSocket);
	AssertNull(asPins.Get(2)->pcPin);
	KillConnectorPins(&asPins);

	KillPlugTest(&sTest);
}


//////////////////////////////////////////////////////////////////////////
//
// A board given another name keeps its plugs, but not one of two with the
// name it had.
//
//////////////////////////////////////////////////////////////////////////
void TestPlugFollowsName(void)
{
	SEditorTest				sTest;
	CComponentProperties	cProperties;
	CComponentView*			pcMother;

	sTest.Init(true);
	MakeMachine(&sTest);
	AddPlug(&sTest.pEditor, 30, 20, "Card", "J1", "Mother", "SLOT1");
	AssertTrue(sTest.pEditor->Simulate("Machine"));
	sTest.pEditor->PushUndo(false);
	pcMother = FindNamed(sTest.pEditor->GetCircuit(), "Mother");

	cProperties.Init();
	sTest.pEditor->GetProperties(pcMother, &cProperties);
	AssertTrue(cProperties.SetValue("name", "Main Board"));
	pcMother = sTest.pEditor->SetProperties(pcMother, &cProperties, ROT_East, false);
	AssertString("Main Board", FindPlug(sTest.pEditor->GetCircuit())->GetEnd(1)->szBoard.Text());
	AssertPlugFault("", FindPlug(sTest.pEditor->GetCircuit()), sTest.pEditor->GetCircuit());
	AssertTrue(sTest.pEditor->Undo());
	AssertString("Mother", FindPlug(sTest.pEditor->GetCircuit())->GetEnd(1)->szBoard.Text());
	AssertInt(TV_High, GetSlotLevel(&sTest, "SLOT1", "2"));

	pcMother = AddPlugInstance(&sTest.pEditor, FindPlug(sTest.pEditor->GetCircuit())->FindBoard(sTest.pEditor->GetCircuit(), 1)->GetInstanceCircuitView(), "Mother", 0, 60);
	AssertTrue(sTest.pEditor->Simulate("Machine"));
	pcMother = sTest.pEditor->SetProperties(pcMother, &cProperties, ROT_East, false);
	AssertString("Main Board", pcMother->GetName());
	AssertString("Mother", FindPlug(sTest.pEditor->GetCircuit())->GetEnd(1)->szBoard.Text());
	cProperties.Kill();

	KillPlugTest(&sTest);
}


//////////////////////////////////////////////////////////////////////////
//
// A plug is drawn with a line to each of its boards.
//
//////////////////////////////////////////////////////////////////////////
void TestPlugPicture(void)
{
	SEditorTest		sTest;
	CCircuitColours	cColours;
	CFileUtil		cFileUtil;

	sTest.Init(true);
	MakeMachine(&sTest);
	AddPlug(&sTest.pEditor, 30, 16, "Card", "J1", "Mother", "SLOT1");
	AssertTrue(sTest.pEditor->Simulate("Machine"));
	cColours.InitDark();
	cFileUtil.RemoveDir("Output" _FS_ "Plugs");
	AssertRenderedCircuit(sTest.pEditor->GetCircuit(), &cColours, 1400, 400, 1, sTest.pEditor->GetViewPath(), sTest.pEditor->GetSimulation(), false, "Plug", &sTest.pFonts);

	//A picture that differs is kept in Output to look at.
	sTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestPlugs(void)
{
	BeginTests();
	DataIOInit();
	DataMemoryInit();

	TestPlugSignals();
	TestPlugProperties();
	TestPlugFaults();
	TestPlugFollowsName();
	TestPlugPicture();

	DataMemoryKill();
	DataIOKill();
	TestStatistics();
}

