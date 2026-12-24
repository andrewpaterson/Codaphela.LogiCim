#include "BaseLib/ConstructorCall.h"
#include "BaseLib/PointerFunctions.h"
#include "BaseLib/GlobalDataTypesIO.h"
#include "BaseLib/DataMemory.h"
#include "BaseLib/FileUtil.h"
#include "BaseLib/Logger.h"
#include "BaseLib/TextFile.h"
#include "StandardLib/Objects.h"
#include "MicroprocessorLib/CircuitSimulation.h"
#include "MicroprocessorLib/FamilyVoltageConfigurationStore.h"
#include "MicroprocessorLib/MemoryChip.h"
#include "MicroprocessorLib/Trace.h"
#include "MicroprocessorLib/Event.h"
#include "MicroprocessorLib/Timeline.h"
#include "LogicimLib/MemoryView.h"
#include "LogicimLib/ComponentProperties.h"
#include "LogicimLib/ComponentViewFactory.h"
#include "LogicimLib/CircuitView.h"
#include "LogicimLib/CircuitFile.h"
#include "TestLib/Assert.h"


//////////////////////////////////////////////////////////////////////////
//
// The memory at the origin, its pins a grid unit apart.
//
//////////////////////////////////////////////////////////////////////////
static CMemoryView* NewMemoryTestView(const char* szPartNumber, const char* szContents, bool bSinglePins)
{
	CMemoryView*		pcMemory;
	SLogicBlockLayout	sLayout;

	sLayout.Init();
	sLayout.bSinglePins = bSinglePins;
	pcMemory = NewMalloc<CMemoryView>();
	pcMemory->Init(0, 0, ROT_East, "IC1", "LVC", false, szPartNumber, szContents, &sLayout);
	return pcMemory;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void WriteMemoryTestFile(const char* szFilename, const char* szBytes)
{
	CFileUtil	cFileUtil;
	CTextFile	cFile;

	cFileUtil.MakeDir("Output");
	cFile.Init(szBytes);
	AssertTrue(cFile.Write(szFilename));
	cFile.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A part is known by its number and speed, whatever its temperature and
// package.
//
//////////////////////////////////////////////////////////////////////////
void TestMemoryParts(void)
{
	size			i;
	SMemoryPart*	psPart;

	psPart = FindMemoryPart("SST39VF010-70-4I-NHE");
	AssertNotNull(psPart);
	AssertString("SST39VF010-70", psPart->szPartNumber);
	AssertTrue(psPart->bFlash);
	AssertInt(17, psPart->iAddressBits);
	AssertFloat(70, (float32)psPart->fAddressAccess, 3);
	AssertString("IS61C256AL-12", FindMemoryPart("IS61C256AL-12TLI")->szPartNumber);
	AssertString("AS7C34096A-8", FindMemoryPart("AS7C34096A-8TIN")->szPartNumber);
	AssertNull(FindMemoryPart("SST39VF010-700"));
	AssertNull(FindMemoryPart("SST39VF010"));
	AssertNull(FindMemoryPart("74LVC273"));
	AssertNull(FindMemoryPart(""));
	AssertNull(FindMemoryPart(NULL));
	AssertNull(GetMemoryPart(NumMemoryParts()));
	for (i = 0; i < NumMemoryParts(); i++)
	{
		AssertTrue(FindMemoryPart(GetMemoryPart(i)->szPartNumber) == GetMemoryPart(i));
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The address and data are each a port, or a pin for each bit.
//
//////////////////////////////////////////////////////////////////////////
void TestMemoryViewPorts(void)
{
	CMemoryView*	pcMemory;

	pcMemory = NewMemoryTestView("IS61WV5128FBLL-10TLI", NULL, false);
	AssertSize(5, pcMemory->NumPortViews());
	AssertSize(19, pcMemory->GetPortView("A0")->NumPortNames());
	AssertSize(8, pcMemory->GetPortView("D0")->NumPortNames());
	AssertTrue(pcMemory->GetPortView("A0")->GetGridPosition().x < 0);
	AssertTrue(pcMemory->GetPortView("D0")->GetGridPosition().x > 0);
	AssertTrue(pcMemory->GetPortView("CE")->IsInverting());
	AssertTrue(pcMemory->GetPortView("OE")->IsInverting());
	AssertTrue(pcMemory->GetPortView("WE")->IsInverting());
	AssertFalse(pcMemory->HasSinglePins());
	SafeKill(pcMemory);

	pcMemory = NewMemoryTestView("IS61C256AL-12TLI", NULL, true);
	AssertSize(15 + 8 + 3, pcMemory->NumPortViews());
	AssertSize(1, pcMemory->GetPortView("A14")->NumPortNames());
	AssertSize(1, pcMemory->GetPortView("D7")->NumPortNames());
	AssertTrue(pcMemory->HasSinglePins());
	SafeKill(pcMemory);

	//One there's no row for is kept, with no pins.
	pcMemory = NewMemoryTestView("IS61C256AL-15TLI", NULL, true);
	AssertNull(pcMemory->GetPart());
	AssertSize(0, pcMemory->NumPortViews());
	AssertString("IS61C256AL-15TLI", pcMemory->GetPartNumber());
	SafeKill(pcMemory);
}


//////////////////////////////////////////////////////////////////////////
//
// Its properties make it again as it was, its whole part number too.
//
//////////////////////////////////////////////////////////////////////////
void TestMemoryViewProperties(void)
{
	CMemoryView*						pcMemory;
	CMemoryView*						pcChanged;
	CComponentProperties				cProperties;
	SComponentPropertiesContext			sContext;
	CFamilyVoltageConfigurationStore	cFamilies;

	cFamilies.Init();
	AssertTrue(cFamilies.Load("Input" _FS_ "PropagationTimes.csv"));
	pcMemory = NewMemoryTestView("SST39VF010-70-4I-NHE", "Flash.bin", false);
	memset(&sContext, 0, sizeof(SComponentPropertiesContext));
	sContext.pcFamilies = &cFamilies;
	cProperties.Init();
	pcMemory->GetProperties(&cProperties, &sContext);
	AssertNull(cProperties.Get("family"));
	AssertString("SST39VF010-70-4I-NHE", cProperties.GetText("partNumber", ""));
	AssertString("Flash.bin", cProperties.GetText("contents", ""));
	pcChanged = NewMalloc<CMemoryView>();
	AssertTrue(pcChanged->InitFromProperties(0, 0, ROT_East, &cProperties, &sContext));
	AssertString("SST39VF010-70-4I-NHE", pcChanged->GetPartNumber());
	AssertString("Flash.bin", pcChanged->GetContents());
	AssertString("IC1", pcChanged->GetName());
	AssertString("LVC", pcChanged->GetFamily());
	AssertFalse(pcChanged->HasSinglePins());
	SafeKill(pcChanged);
	cProperties.Kill();
	SafeKill(pcMemory);
	cFamilies.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The contents' path is saved from the circuit file's folder, and is the
// full one again after it's saved and when it's loaded.
//
//////////////////////////////////////////////////////////////////////////
void TestMemoryViewFile(void)
{
	CCircuitView	cSaved;
	CCircuitView	cLoaded;
	CMemoryView*	pcMemory;
	CFileUtil		cFileUtil;
	CChars			szContents;
	CTextFile		cFile;

	cFileUtil.MakeDir("Output");
	cFileUtil.MakeDir("Output" _FS_ "MemoryCircuits");
	szContents.Init("Output" _FS_ "MemoryFlash" _FS_ "Flash.bin");
	cFileUtil.FullPath(&szContents);

	cSaved.Init();
	cSaved.Add(NewMemoryTestView("SST39VF010-70-4I-NHE", szContents.Text(), false));
	pcMemory = NewMemoryTestView("IS61C256AL-12TLI", NULL, true);
	pcMemory->SetPosition(40, 0);
	cSaved.Add(pcMemory);
	AssertTrue(SaveCircuitFile(&cSaved, "Output" _FS_ "MemoryCircuits" _FS_ "Memory.xml"));
	AssertString(szContents.Text(), ((CMemoryView*)cSaved.GetComponent(0))->GetContents());

	cFile.Init();
	AssertTrue(cFile.Read("Output" _FS_ "MemoryCircuits" _FS_ "Memory.xml"));
	AssertTrue(strstr(cFile.Text(), "partNumber=\"SST39VF010-70-4I-NHE\" contents=\"../MemoryFlash/Flash.bin\" singlePins=\"false\"") != NULL);
	cFile.Kill();

	cLoaded.Init();
	AssertTrue(LoadCircuitFile(&cLoaded, "Output" _FS_ "MemoryCircuits" _FS_ "Memory.xml"));
	AssertSize(2, cLoaded.NumComponents());
	pcMemory = (CMemoryView*)cLoaded.GetComponent(0);
	AssertString(szContents.Text(), pcMemory->GetContents());
	AssertString("SST39VF010-70-4I-NHE", pcMemory->GetPartNumber());
	AssertFalse(pcMemory->HasSinglePins());
	AssertSize(5, pcMemory->NumPortViews());
	pcMemory = (CMemoryView*)cLoaded.GetComponent(1);
	AssertString("", pcMemory->GetContents());
	AssertTrue(pcMemory->HasSinglePins());
	cLoaded.Kill();
	cSaved.Kill();
	szContents.Kill();
	cFileUtil.RemoveDir("Output" _FS_ "MemoryCircuits");
}


//////////////////////////////////////////////////////////////////////////
//
// Simulated, a flash has its file's bytes and $FF after them; one whose
// file isn't there is an error and all $FF.  An SRAM has its file's too.
//
//////////////////////////////////////////////////////////////////////////
void TestMemoryViewSimulation(void)
{
	CFamilyVoltageConfigurationStore	cFamilies;
	Ptr<CCircuitSimulation>				pSimulation;
	CCircuitView						cCircuit;
	CViewPaths							cPaths;
	CViewPath*							pcPath;
	CMemoryView*						apcMemories[3];
	CMemoryChip*						pcChip;
	CFileUtil							cFileUtil;
	SLogConfig							sLogConfig;
	size								i;
	const char*							aszParts[] = { "SST39VF010-70", "SST39LF040-55", "IS61C256AL-12" };
	const char*							aszContents[] = { "Output" _FS_ "Memory.bin", "Output" _FS_ "NoMemory.bin", "Output" _FS_ "Memory.bin" };

	WriteMemoryTestFile("Output" _FS_ "Memory.bin", "HCP65");
	ObjectsInit();
	CEvent::ResetNextID();
	CTrace::ResetNextID();
	cFamilies.Init();
	AssertTrue(cFamilies.Load("Input" _FS_ "PropagationTimes.csv"));
	pSimulation = OTMallocHeldByRoot<CCircuitSimulation>("Memories");
	cCircuit.Init();
	cPaths.Init();
	pcPath = cPaths.AddTop(&cCircuit);
	for (i = 0; i < 3; i++)
	{
		apcMemories[i] = NewMemoryTestView(aszParts[i], aszContents[i], false);
		apcMemories[i]->SetPosition((int32)i * 40, 0);
		cCircuit.Add(apcMemories[i]);
	}

	sLogConfig = gcLogger.SetSilent();
	AssertTrue(cCircuit.CreateSimulation(pcPath, &pSimulation, &cFamilies));
	gcLogger.SetConfig(&sLogConfig);

	pcChip = (CMemoryChip*)apcMemories[0]->GetIntegratedCircuit(pcPath, &pSimulation);
	AssertTrue(pcChip->IsFlash());
	AssertSize(128 KB, pcChip->GetSize());
	AssertInt('H', pcChip->GetByte(0));
	AssertInt('5', pcChip->GetByte(4));
	AssertInt(0xff, pcChip->GetByte(5));
	pcChip = (CMemoryChip*)apcMemories[1]->GetIntegratedCircuit(pcPath, &pSimulation);
	AssertInt(0xff, pcChip->GetByte(0));
	pcChip = (CMemoryChip*)apcMemories[2]->GetIntegratedCircuit(pcPath, &pSimulation);
	AssertFalse(pcChip->IsFlash());
	AssertSize(32 KB, pcChip->GetSize());
	AssertInt('H', pcChip->GetByte(0));
	AssertTrue(pcChip->IsKnown(4));
	AssertSize(17, apcMemories[0]->GetPortView("A0")->NumPorts(pcPath, &pSimulation));
	AssertSize(8, apcMemories[0]->GetPortView("D0")->NumPorts(pcPath, &pSimulation));

	cCircuit.Kill();
	cPaths.Kill();
	ORoot()->Remove(pSimulation);
	pSimulation = NULL;
	cFamilies.Kill();
	ObjectsDiscard();
	ObjectsKill();
	cFileUtil.Delete("Output" _FS_ "Memory.bin");
}


//////////////////////////////////////////////////////////////////////////
//
// A saved simulation has what was written to a memory since its file was
// read, and none of the file.
//
//////////////////////////////////////////////////////////////////////////
void TestMemoryViewSimulationSaved(void)
{
	CFamilyVoltageConfigurationStore	cFamilies;
	Ptr<CCircuitSimulation>				pSimulation;
	Ptr<CCircuitSimulation>				pLoaded;
	CCircuitView						cCircuit;
	CCircuitView						cLoaded;
	CViewPaths							cPaths;
	CViewPath*							pcPath;
	CViewPath*							pcLoadedPath;
	CMemoryView*						pcMemory;
	CMemoryChip*						pcChip;
	CFileUtil							cFileUtil;
	CTextFile							cFile;
	CChars								szContents;

	WriteMemoryTestFile("Output" _FS_ "Memory.bin", "HCP65");
	szContents.Init("Output" _FS_ "Memory.bin");
	cFileUtil.FullPath(&szContents);
	ObjectsInit();
	CEvent::ResetNextID();
	CTrace::ResetNextID();
	cFamilies.Init();
	AssertTrue(cFamilies.Load("Input" _FS_ "PropagationTimes.csv"));
	pSimulation = OTMallocHeldByRoot<CCircuitSimulation>("Memories");
	cCircuit.Init();
	cPaths.Init();
	pcPath = cPaths.AddTop(&cCircuit);
	pcMemory = NewMemoryTestView("IS61C256AL-12", szContents.Text(), false);
	cCircuit.Add(pcMemory);
	AssertTrue(cCircuit.CreateSimulation(pcPath, &pSimulation, &cFamilies));
	pSimulation->GetTimeline()->Run();
	pcChip = (CMemoryChip*)pcMemory->GetIntegratedCircuit(pcPath, &pSimulation);
	pcChip->SetByte(1, 0x5a);
	AssertTrue(SaveCircuitFile(&cCircuit, pcPath, &pSimulation, "Output" _FS_ "MemorySimulation.xml"));

	cFile.Init();
	AssertTrue(cFile.Read("Output" _FS_ "MemorySimulation.xml"));
	AssertTrue(strstr(cFile.Text(), "<Written address=") != NULL);
	AssertTrue(strstr(cFile.Text(), "bytes=\"5A\"") != NULL);
	cFile.Kill();

	pLoaded = OTMallocHeldByRoot<CCircuitSimulation>("Memories");
	cLoaded.Init();
	pcLoadedPath = cPaths.AddTop(&cLoaded);
	AssertTrue(LoadCircuitFile(&cLoaded, pcLoadedPath, &pLoaded, &cFamilies, "Output" _FS_ "MemorySimulation.xml"));
	pcChip = (CMemoryChip*)((CMemoryView*)cLoaded.GetComponent(0))->GetIntegratedCircuit(pcLoadedPath, &pLoaded);
	AssertInt('H', pcChip->GetByte(0));
	AssertInt(0x5a, pcChip->GetByte(1));
	AssertInt('P', pcChip->GetByte(2));

	//noinspection DuplicatedCode: kills this test's own two circuits and simulations; TestViewPathTwoSimulations has one circuit.
	cLoaded.Kill();
	cCircuit.Kill();
	cPaths.Kill();
	ORoot()->Remove(pLoaded);
	pLoaded = NULL;
	ORoot()->Remove(pSimulation);
	pSimulation = NULL;
	cFamilies.Kill();
	ObjectsDiscard();
	ObjectsKill();
	szContents.Kill();
	cFileUtil.Delete("Output" _FS_ "Memory.bin");
	cFileUtil.Delete("Output" _FS_ "MemorySimulation.xml");
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestMemoryView(void)
{
	BeginTests();
	DataIOInit();
	DataMemoryInit();

	TestMemoryParts();
	TestMemoryViewPorts();
	TestMemoryViewProperties();
	TestMemoryViewFile();
	TestMemoryViewSimulation();
	TestMemoryViewSimulationSaved();

	DataMemoryKill();
	DataIOKill();
	TestStatistics();
}

