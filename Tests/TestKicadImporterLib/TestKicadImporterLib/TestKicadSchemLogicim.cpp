#include "BaseLib/FileUtil.h"
#include "BaseLib/Logger.h"
#include "BaseLib/TextFile.h"
#include "BaseLib/GlobalDataTypesIO.h"
#include "BaseLib/DataMemory.h"
#include "BaseLib/Chars.h"
#include "BaseLib/ArrayInt.h"
#include "BaseLib/Jobs.h"
#include "BaseLib/Number.h"
#include "BaseLib/NativeThread.h"
#include "BaseLib/UnionFind.h"
#include "BaseLib/XMLWriter.h"
#include "StandardLib/Objects.h"
#include "MicroprocessorLib/Pin.h"
#include "LogicimLib/CircuitFile.h"
#include "LogicimLib/Logic74View.h"
#include "LogicimLib/CircuitFonts.h"
#include "LogicimLib/TunnelView.h"
#include "LogicimLib/SubcircuitInstanceView.h"
#include "LogicimLib/MemoryView.h"
#include "LogicimLib/ProgrammableLogicView.h"
#include "LogicimLib/W65C816View.h"
#include "LogicimLib/ClockView.h"
#include "KicadLib/KicadSchemSubnetGraph.h"
#include "KicadLib/KicadPathVariables.h"
#include "KicadLib/KicadSymbolLibraries.h"
#include "KicadImporterLib/KicadSchemLogicimConverter.h"
#include "KicadImporterLib/KicadSchemBoards.h"
#include "KicadImporterLib/KicadSchemSupplyNames.h"
#include "TestLib/Assert.h"
#include "TestLib/AssertFile.h"
#include "TestKicadSchemBoard.h"
#include "TestKicadSchemMaker.h"


#define KICAD_SCHEM_LOGICIM_FONTS		"Input" _FS_ "Fonts"
#define KICAD_SCHEM_LOGICIM_TEST_BITS	64


extern char gszKicadSchemTestFile[];
extern char gszKicadSchemBusTestFile[];
extern char gszKicadSchemNetlistTestFile[];


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicFunction(void)
{
	CChars	szFamily;
	CChars	szPartType;

	szFamily.Init();
	AssertInt(KSLF_And, ParseKicadSchemLogicFunction("Nexperia:74LVC08APW,112_Multi", &szFamily));
	AssertString("LVC", szFamily.Text());
	AssertInt(KSLF_And, ParseKicadSchemLogicFunction("Nexperia:74LVC1G08GV,125", &szFamily));
	AssertInt(KSLF_Inverter, ParseKicadSchemLogicFunction("74LVC2G04GW-Q100H_Multi", &szFamily));
	AssertInt(KSLF_Inverter, ParseKicadSchemLogicFunction("Texas_Instruments:SN74LVC14APWRG4 _Multi", &szFamily));
	AssertInt(KSLF_Nand, ParseKicadSchemLogicFunction("74HC00", &szFamily));
	AssertString("HC", szFamily.Text());
	AssertInt(KSLF_Nand, ParseKicadSchemLogicFunction("74AC00", &szFamily));
	AssertString("AC", szFamily.Text());
	AssertInt(KSLF_Nand, ParseKicadSchemLogicFunction("Texas_Instruments:SN74F30DR", &szFamily));
	AssertString("F", szFamily.Text());
	AssertInt(KSLF_Or, ParseKicadSchemLogicFunction("74AHCT32", &szFamily));
	AssertString("AHCT", szFamily.Text());
	AssertInt(KSLF_DFlipFlop, ParseKicadSchemLogicFunction("Nexperia:74LVC74APW,118_Multi", &szFamily));
	AssertInt(KSLF_Nor, ParseKicadSchemLogicFunction("74LVC02APW,118", &szFamily));
	AssertInt(KSLF_Xor, ParseKicadSchemLogicFunction("74VHCT86", &szFamily));
	AssertString("VHCT", szFamily.Text());
	AssertInt(KSLF_None, ParseKicadSchemLogicFunction("Nexperia:74LVC574APW,118", &szFamily));
	AssertInt(KSLF_None, ParseKicadSchemLogicFunction("Texas_Instruments:CD74HCT40105M", &szFamily));
	AssertInt(KSLF_None, ParseKicadSchemLogicFunction("Device:R", &szFamily));
	AssertInt(KSLF_None, ParseKicadSchemLogicFunction("W65C02S", &szFamily));
	AssertInt(KSLF_None, ParseKicadSchemLogicFunction("1748", &szFamily));
	AssertInt(KSLF_None, ParseKicadSchemLogicFunction(NULL, &szFamily));
	szFamily.Kill();

	szFamily.Init();
	szPartType.Init();
	AssertInt(KSLF_Inverter, ParseKicadSchemLogicFunction("Nexperia:74LVC2G04GW-Q100H_Multi", &szFamily, &szPartType));
	AssertString("2G04", szPartType.Text());
	AssertInt(KSLF_Inverter, ParseKicadSchemLogicFunction("SN74LVC14APWR", &szFamily, &szPartType));
	AssertString("14", szPartType.Text());
	AssertString("LVC", szFamily.Text());
	AssertInt(KSLF_Or, ParseKicadSchemLogicFunction("Texas_Instruments:SN74LVC1G332DCKRG4", &szFamily, &szPartType));
	AssertString("1G332", szPartType.Text());

	//A small part with TTL inputs has its family's T after its G.
	AssertInt(KSLF_Or, ParseKicadSchemLogicFunction("onsemi:M74VHC1GT32DFT1G", &szFamily, &szPartType));
	AssertString("1G32", szPartType.Text());
	AssertString("VHCT", szFamily.Text());

	AssertTrue(ParseKicadSchemLogic74Part("Texas_Instruments:SN74LVC2T45DCTR", &szFamily, &szPartType));
	AssertString("2T45", szPartType.Text());
	AssertString("LVC", szFamily.Text());
	AssertTrue(ParseKicadSchemLogic74Part("Nexperia:74ALVC164245DGG,11_Multi", &szFamily, &szPartType));
	AssertString("164245", szPartType.Text());
	AssertString("ALVC", szFamily.Text());
	AssertTrue(ParseKicadSchemLogic74Part("Nexperia:74LVC1G125GV-Q100", &szFamily, &szPartType));
	AssertString("1G125", szPartType.Text());
	AssertTrue(ParseKicadSchemLogic74Part("Quality:QS3253S1G", &szFamily, &szPartType));
	AssertString("3253", szPartType.Text());
	AssertString("QS", szFamily.Text());
	AssertTrue(ParseKicadSchemLogic74Part("Nexperia:74LVC1GX04GW,125", &szFamily, &szPartType));
	AssertString("1GX04", szPartType.Text());
	AssertString("LVC", szFamily.Text());
	AssertTrue(ParseKicadSchemLogic74Part("Texas_Instruments:SN74CBT3244CPWR", &szFamily, &szPartType));
	AssertString("3244", szPartType.Text());
	AssertString("CBT", szFamily.Text());
	AssertTrue(ParseKicadSchemLogic74Part("Nexperia:CBT3244AD,112", &szFamily, &szPartType));
	AssertString("3244", szPartType.Text());
	AssertString("CBT", szFamily.Text());
	AssertTrue(ParseKicadSchemLogic74Part("Diodes_Inc:PI3B3251QE", &szFamily, &szPartType));
	AssertString("3251", szPartType.Text());
	AssertString("PI3B", szFamily.Text());
	AssertTrue(ParseKicadSchemLogic74Part("Nexperia:LSF0204PW-Q100J", &szFamily, &szPartType));
	AssertString("0204", szPartType.Text());
	AssertString("LSF", szFamily.Text());
	AssertFalse(ParseKicadSchemLogic74Part("Texas_Instruments:SN74CBT9999", &szFamily, &szPartType));
	szPartType.Kill();
	szFamily.Kill();

	//An oscillator's frequency is in its part number.
	AssertDouble(100000000, GetKicadSchemOscillatorFrequency("XLH735100.000000I"), 3);
	AssertDouble(25175000, GetKicadSchemOscillatorFrequency("XLH736025.175000I"), 3);
	AssertDouble(32768, GetKicadSchemOscillatorFrequency("ASVK-32.768KHZ-LJT"), 3);
	AssertDouble(1843200, GetKicadSchemOscillatorFrequency("LFSPXO020733"), 3);
	AssertDouble(0, GetKicadSchemOscillatorFrequency("74LVC1G04"), 3);
	AssertDouble(0, GetKicadSchemOscillatorFrequency(""), 3);
	AssertInt(LBK_Processor, GetKicadSchemChipKind("W65C816S6TQG-14"));
	AssertInt(LBK_SerialOscillator, GetKicadSchemChipKind("LTC6903CMS8#PBF"));
	AssertInt(LBK_ParallelInterface, GetKicadSchemChipKind("W65C22S6TQG-14"));
	AssertInt(LBK_SDCard, GetKicadSchemChipKind("503398-1892"));
	AssertInt(LBK_NumKinds, GetKicadSchemChipKind(""));
	AssertInt(LBK_NumKinds, GetKicadSchemChipKind("W65C02S6TQG-14"));
	AssertTrue(IsKicadSchemUnmodelledPin(LBK_LineTransceiver, "C1+"));
	AssertFalse(IsKicadSchemUnmodelledPin(LBK_RealTimeClock, "C1+"));
	AssertTrue(IsKicadSchemUnmodelledPin(LBK_RealTimeClock, "~{WDO}"));

	AssertString("Nand", KicadSchemLogicFunctionName(KSLF_Nand));
	AssertTrue(IsKicadSchemLogicimFamily("HCT"));
	AssertTrue(IsKicadSchemLogicimFamily("HC"));
	AssertTrue(IsKicadSchemLogicimFamily("AHC"));
	AssertTrue(IsKicadSchemLogicimFamily("VHC"));
	AssertFalse(IsKicadSchemLogicimFamily("AC"));
	AssertFalse(IsKicadSchemLogicimFamily(""));
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicimNames(void)
{
	AssertTrue(IsKicadSchemGroundName("GND"));
	AssertTrue(IsKicadSchemGroundName("gnda"));
	AssertTrue(IsKicadSchemGroundName("VSS"));
	AssertFalse(IsKicadSchemGroundName("VCC"));
	AssertFalse(IsKicadSchemGroundName("+5V"));
	AssertTrue(IsKicadSchemNoConnectName("NC"));
	AssertTrue(IsKicadSchemNoConnectName("N.C._2"));
	AssertFalse(IsKicadSchemNoConnectName("NCS"));
	AssertTrue(IsKicadSchemPowerPinName("N.C._1"));
	AssertTrue(IsKicadSchemPowerPinName("REFB"));

	AssertFloat(5.0f, GetKicadSchemSupplyVoltage("+5V"), 4);
	AssertFloat(3.3f, GetKicadSchemSupplyVoltage("+3V3"), 4);
	AssertFloat(3.3f, GetKicadSchemSupplyVoltage("3.3V"), 4);
	AssertFloat(12.0f, GetKicadSchemSupplyVoltage("12VOut"), 4);
	AssertFloat(5.0f, GetKicadSchemSupplyVoltage("VCC"), 4);
	AssertTrue(HasKicadSchemVoltage("3.3VOut"));
	AssertTrue(HasKicadSchemVoltage("+3V3"));
	AssertTrue(HasKicadSchemVoltage("/12V_{0}"));
	AssertFalse(HasKicadSchemVoltage("VOUT"));
	AssertFalse(HasKicadSchemVoltage("~{NMI2}"));
	AssertFalse(HasKicadSchemVoltage(NULL));

	//Labels named as supplies, and the ordinary nets named like them on the Pico boards.
	AssertTrue(IsKicadSchemSupplyLabel("GND"));
	AssertTrue(IsKicadSchemSupplyLabel("GND_{OUT1}"));
	AssertTrue(IsKicadSchemSupplyLabel("3.3V"));
	AssertTrue(IsKicadSchemSupplyLabel("18V"));
	AssertTrue(IsKicadSchemSupplyLabel("-5V"));
	AssertTrue(IsKicadSchemSupplyLabel("1.25V"));
	AssertTrue(IsKicadSchemSupplyLabel("VCC"));
	AssertTrue(IsKicadSchemSupplyLabel("VCCIO"));
	AssertTrue(IsKicadSchemSupplyLabel("VCCINT"));
	AssertFalse(IsKicadSchemSupplyLabel("GNDb"));
	AssertFalse(IsKicadSchemSupplyLabel("GND_{A} EN"));
	AssertFalse(IsKicadSchemSupplyLabel("GND_{TOP}"));
	AssertFalse(IsKicadSchemSupplyLabel("GND_{1}"));
	AssertFalse(IsKicadSchemSupplyLabel("GND_{OUT}"));
	AssertFalse(IsKicadSchemSupplyLabel("+3V3"));
	AssertFalse(IsKicadSchemSupplyLabel("3.V"));
	AssertFalse(IsKicadSchemSupplyLabel("V"));
	AssertFloat(0.0f, GetKicadSchemSupplyLabelVoltage("GND_{OUT2}"), 4);
	AssertFloat(-5.0f, GetKicadSchemSupplyLabelVoltage("-5V"), 4);
	AssertFloat(1.25f, GetKicadSchemSupplyLabelVoltage("1.25V"), 4);
	AssertFloat(5.0f, GetKicadSchemSupplyLabelVoltage("VCCINT"), 4);

	AssertInt(ROT_East, GetKicadSchemRotation(ROT_East, 0));
	AssertInt(ROT_North, GetKicadSchemRotation(ROT_East, 90));
	AssertInt(ROT_West, GetKicadSchemRotation(ROT_East, 180));
	AssertInt(ROT_South, GetKicadSchemRotation(ROT_East, 270));
	AssertInt(ROT_South, GetKicadSchemRotation(ROT_East, -90));
	AssertInt(ROT_West, GetKicadSchemRotation(ROT_North, 90));
	AssertInt(ROT_East, GetKicadSchemRotation(ROT_South, 90));
}


//////////////////////////////////////////////////////////////////////////
//
// An L of two wires from (0, 0) right to (10, 0) and down to (10, 20),
// with a pin on its middle at (10, 5).
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemSubnetGraph(void)
{
	CKicadSchemSubnet		cSubnet;
	CKicadSchemWire			cAcross;
	CKicadSchemWire			cDown;
	CKicadSchemSubnetGraph	cGraph;
	SFloat64Vec2			sStart;
	SFloat64Vec2			sCorner;
	SFloat64Vec2			sEnd;
	SFloat64Vec2			sMiddle;
	size					uiStart;
	size					uiEnd;
	size					uiMiddle;
	CArrayInt				aiTargets;
	CArrayInt				aiPath;
	CArrayFloat64Vec2		asPath;
	size					i;
	bool					bHorizontal;

	sStart.Init(0, 0);
	sCorner.Init(10, 0);
	sEnd.Init(10, 20);
	sMiddle.Init(10, 5);
	cAcross.Init(&sStart, &sCorner, false);
	cDown.Init(&sCorner, &sEnd, false);
	cSubnet.Init();
	cSubnet.AddWire(&cAcross);
	cSubnet.AddWire(&cDown);

	cGraph.Init(&cSubnet);
	uiStart = cGraph.AddPoint(&sStart);
	uiEnd = cGraph.AddPoint(&sEnd);
	uiMiddle = cGraph.AddPoint(&sMiddle);
	AssertSize(uiStart, cGraph.AddPoint(&sStart));
	cGraph.Build();
	AssertSize(4, cGraph.NumPoints());
	AssertSize(3, cGraph.NumEdges());

	aiTargets.Init();
	aiTargets.Add((int)uiEnd);
	aiPath.Init();
	AssertTrue(cGraph.FindPath(uiStart, &aiTargets, &aiPath));
	AssertSize(4, aiPath.NumElements());
	AssertInt((int)uiStart, aiPath.GetValue(0));
	AssertInt((int)uiMiddle, aiPath.GetValue(2));
	AssertInt((int)uiEnd, aiPath.GetValue(3));

	asPath.Init();
	for (i = 0; i < aiPath.NumElements(); i++)
	{
		asPath.Add(cGraph.GetPoint(aiPath.GetValue(i)));
	}
	AssertDouble(1.0, CKicadSchemSubnetGraph::GetBendFraction(&asPath, &bHorizontal), 6);
	AssertTrue(bHorizontal);
	asPath.Kill();

	//Back up from the end: down (up the page) first, turning at the top, a whole way up.
	aiTargets.ReInit();
	aiTargets.Add((int)uiStart);
	aiPath.ReInit();
	AssertTrue(cGraph.FindPath(uiEnd, &aiTargets, &aiPath));
	asPath.Init();
	for (i = 0; i < aiPath.NumElements(); i++)
	{
		asPath.Add(cGraph.GetPoint(aiPath.GetValue(i)));
	}
	AssertDouble(1.0, CKicadSchemSubnetGraph::GetBendFraction(&asPath, &bHorizontal), 6);
	AssertFalse(bHorizontal);
	asPath.Kill();

	//A Z from (0, 0) to (20, 10) turning down at x 5.
	asPath.Init();
	sStart.Init(0, 0);
	asPath.Add(&sStart);
	sStart.Init(5, 0);
	asPath.Add(&sStart);
	sStart.Init(5, 10);
	asPath.Add(&sStart);
	sStart.Init(20, 10);
	asPath.Add(&sStart);
	AssertDouble(0.25, CKicadSchemSubnetGraph::GetBendFraction(&asPath, &bHorizontal), 6);
	AssertTrue(bHorizontal);
	asPath.Kill();

	asPath.Init();
	asPath.Add(&sStart);
	AssertDouble(0.5, CKicadSchemSubnetGraph::GetBendFraction(&asPath, &bHorizontal), 6);
	asPath.Kill();

	aiPath.Kill();
	aiTargets.Kill();
	cGraph.Kill();
	cSubnet.Kill();
	cDown.Kill();
	cAcross.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The port as "owner.port (x, y)".
//
//////////////////////////////////////////////////////////////////////////
void AppendKicadSchemLogicimPort(CChars* psz, CPortView* pcPortView)
{
	psz->Append(pcPortView->GetOwner()->GetName());
	psz->Append('.');
	psz->Append(pcPortView->GetPortName(0));
	psz->Append(" (");
	psz->Append(pcPortView->GetGridPosition().x);
	psz->Append(", ");
	psz->Append(pcPortView->GetGridPosition().y);
	psz->Append(')');
}


//////////////////////////////////////////////////////////////////////////
//
// The bit is joined to the others of its net (pcNet, a group's), the first of
// which is kept in papcNets and paiBits.  szCircuit and pcPortView name it if
// it isn't.
//
//////////////////////////////////////////////////////////////////////////
void AssertKicadSchemLogicimNetBit(CArrayTemplatePtr<CKicadSchemNet>* papcNets, CArrayInt* paiBits, CKicadSchemNet* pcNet, int iBit, const char* szCircuit, CPortView* pcPortView)
{
	size	uiNet;
	CChars	szJoined;
	CChars	szApart;

	uiNet = papcNets->Find(pcNet);
	if (uiNet == ARRAY_ELEMENT_NOT_FOUND)
	{
		papcNets->Add(pcNet);
		paiBits->Add(iBit);
		return;
	}
	if (paiBits->GetValue(uiNet) != iBit)
	{
		szJoined.Init(szCircuit);
		szJoined.Append(": all of ");
		szJoined.Append(pcNet->GetName());
		szApart.Init("apart: ");
		AppendKicadSchemLogicimPort(&szApart, pcPortView);
		AssertString(szJoined.Text(), szApart.Text());
		szApart.Kill();
		szJoined.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Each net KiCad has is one bit of the circuit's wiring (a bit of pcBits, of
// the port groups pcParents, whose ports are papcPorts after uiTraces): every
// component's pin on it, and every line of a bus port.  Not a net with
// supplies, which are each a supply of their own.
//
//////////////////////////////////////////////////////////////////////////
void AssertKicadSchemLogicimNets(CKicadSchemLogicimConverter* pcConverter, CArrayPortViewPtr* papcPorts, size uiTraces, CUnionFind* pcParents, CUnionFind* pcBits)
{
	CKicadSchemLogicimModel*			pcModel;
	CKicadSchemLogicimBuses*			pcBuses;
	SKicadSchemLogicimTerminal*			psTerminal;
	SKicadSchemLogicimBusPort*			psPort;
	CArrayTemplatePtr<CKicadSchemNet>	apcSupplies;
	CArrayTemplatePtr<CKicadSchemNet>	apcNets;
	CArrayInt							aiBits;
	CKicadSchemNet*						pcNet;
	const char*							szCircuit;
	size								uiGroup;
	size								i;
	size								j;

	pcModel = pcConverter->GetModel();
	pcBuses = pcConverter->GetBuses();
	szCircuit = pcConverter->GetCircuit()->GetTypeName();
	apcSupplies.Init();
	apcNets.Init();
	aiBits.Init();
	for (i = 0; i < pcModel->NumTerminals(); i++)
	{
		psTerminal = pcModel->GetTerminal(i);
		if (pcModel->GetItem(psTerminal->uiItem)->eKind == KSLIK_Supply)
		{
			apcSupplies.Add(pcModel->GetGroup(psTerminal->pcSubnet->GetNet()));
		}
	}
	for (i = 0; i < pcModel->NumTerminals(); i++)
	{
		psTerminal = pcModel->GetTerminal(i);
		pcNet = pcModel->GetGroup(psTerminal->pcSubnet->GetNet());
		if (!psTerminal->bBus && (apcSupplies.Find(pcNet) == ARRAY_ELEMENT_NOT_FOUND))
		{
			uiGroup = pcParents->Find(uiTraces + papcPorts->Find(psTerminal->pcPortView));
			AssertKicadSchemLogicimNetBit(&apcNets, &aiBits, pcNet, (int)pcBits->Find(uiGroup * KICAD_SCHEM_LOGICIM_TEST_BITS), szCircuit, psTerminal->pcPortView);
		}
	}
	for (i = 0; i < pcBuses->NumPorts(); i++)
	{
		psPort = pcBuses->GetPort(i);
		uiGroup = pcParents->Find(uiTraces + papcPorts->Find(psPort->pcPortView));
		for (j = 0; j < psPort->uiNumBits; j++)
		{
			pcNet = pcModel->GetGroup(pcBuses->GetPortLine(psPort, j)->GetNet());
			if (apcSupplies.Find(pcNet) == ARRAY_ELEMENT_NOT_FOUND)
			{
				AssertKicadSchemLogicimNetBit(&apcNets, &aiBits, pcNet, (int)pcBits->Find(uiGroup * KICAD_SCHEM_LOGICIM_TEST_BITS + j), szCircuit, psPort->pcPortView);
			}
		}
	}
	aiBits.Kill();
	apcNets.Kill();
	apcSupplies.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit's ports joined as Logicim's wiring joins them (see
// CCircuitWiring::JoinLevel): wires that touch, ports on wires, ports at
// the same place and ports of tunnels with the same name; and their bits
// where splitters join them.  Every subnet's terminals must be joined, no
// bit can be of two different nets, and each net must be one bit (see
// AssertKicadSchemLogicimNets).
//
//////////////////////////////////////////////////////////////////////////
void AssertKicadSchemLogicimWired(CKicadSchemLogicimConverter* pcConverter)
{
	CCircuitView*					pcCircuit;
	CKicadSchemLogicimModel*		pcModel;
	CArrayPortViewPtr				apcPorts;
	CUnionFind						cParents;
	CArrayTemplatePtr<CKicadSchemNet>	apcGroupNets;
	CArrayInt						aiSubnetGroups;
	size							uiTraces;
	size							i;
	size							j;
	const char*						szName;
	const char*						szOtherName;
	SKicadSchemLogicimTerminal*		psTerminal;
	int								iGroup;
	CKicadSchemNet*					pcNet;
	size							uiSubnet;
	CChars							szFirst;
	CChars							szThis;
	CUnionFind						cBits;
	CArrayPortBitJoin				asJoins;
	SPortBitJoin*					psJoin;
	int								iBit;

	pcCircuit = pcConverter->GetCircuit();
	pcModel = pcConverter->GetModel();
	apcPorts.Init();
	pcCircuit->CollectPortViews(&apcPorts);
	uiTraces = pcCircuit->NumTraces();
	cParents.Init();
	cParents.AddNum(uiTraces + apcPorts.NumElements());
	for (i = 0; i < uiTraces; i++)
	{
		for (j = i + 1; j < uiTraces; j++)
		{
			if (pcCircuit->GetTrace(i)->Touches(pcCircuit->GetTrace(j)))
			{
				cParents.Join(i, j);
			}
		}
	}
	for (i = 0; i < apcPorts.NumElements(); i++)
	{
		for (j = 0; j < uiTraces; j++)
		{
			if (pcCircuit->GetTrace(j)->Contains(apcPorts.GetPtr(i)->GetGridPosition()))
			{
				cParents.Join(uiTraces + i, j);
			}
		}
		szName = apcPorts.GetPtr(i)->GetOwner()->GetConnectionName();
		for (j = i + 1; j < apcPorts.NumElements(); j++)
		{
			szOtherName = apcPorts.GetPtr(j)->GetOwner()->GetConnectionName();
			if ((apcPorts.GetPtr(i)->GetGridPosition() == apcPorts.GetPtr(j)->GetGridPosition()) ||
				((szName != NULL) && (szOtherName != NULL) && (StringCompare(szName, szOtherName) == 0)))
			{
				cParents.Join(uiTraces + i, uiTraces + j);
			}
		}
	}

	//The bits of each group, joined where components (splitters) join them.
	cBits.Init();
	cBits.AddNum(cParents.NumElements() * KICAD_SCHEM_LOGICIM_TEST_BITS);
	for (i = 0; i < pcCircuit->NumComponents(); i++)
	{
		asJoins.Init();
		pcCircuit->GetComponent(i)->GetBitJoins(&asJoins);
		for (j = 0; j < asJoins.NumElements(); j++)
		{
			psJoin = asJoins.Get(j);
			AssertTrue((psJoin->uiFromBit < KICAD_SCHEM_LOGICIM_TEST_BITS) && (psJoin->uiToBit < KICAD_SCHEM_LOGICIM_TEST_BITS));
			cBits.Join(cParents.Find(uiTraces + apcPorts.Find(psJoin->pcFrom)) * KICAD_SCHEM_LOGICIM_TEST_BITS + psJoin->uiFromBit,
					   cParents.Find(uiTraces + apcPorts.Find(psJoin->pcTo)) * KICAD_SCHEM_LOGICIM_TEST_BITS + psJoin->uiToBit);
		}
		asJoins.Kill();
	}

	apcGroupNets.Init();
	for (i = 0; i < cBits.NumElements(); i++)
	{
		apcGroupNets.Add(NULL);
	}
	aiSubnetGroups.Init();
	for (i = 0; i < pcModel->NumTerminals(); i++)
	{
		aiSubnetGroups.Add(-1);
	}
	for (i = 0; i < pcModel->NumTerminals(); i++)
	{
		psTerminal = pcModel->GetTerminal(i);
		iGroup = (int)cParents.Find(uiTraces + apcPorts.Find(psTerminal->pcPortView));

		//Nothing of another net, bit for bit (a bus's own terminals are many nets); nets series resistors join are
		//one, their group's.
		pcNet = pcModel->GetGroup(psTerminal->pcSubnet->GetNet());
		iBit = (int)cBits.Find((size)iGroup * KICAD_SCHEM_LOGICIM_TEST_BITS);
		if (!psTerminal->bBus)
		{
			if (apcGroupNets.GetPtr(iBit) == NULL)
			{
				apcGroupNets.SetPtr(iBit, pcNet);
			}
		}
		if ((!psTerminal->bBus) && (apcGroupNets.GetPtr(iBit) != pcNet))
		{
			//Names the two nets that are joined.
			szFirst.Init(pcConverter->GetCircuit()->GetTypeName());
			szFirst.Append(": ");
			szFirst.Append(apcGroupNets.GetPtr(iBit)->GetName());
			szThis.Init(pcNet->GetName());
			szThis.Append(" at ");
			AppendKicadSchemLogicimPort(&szThis, psTerminal->pcPortView);
			AssertString(szFirst.Text(), szThis.Text());
			szThis.Kill();
			szFirst.Kill();
		}

		//All of its subnet: the first terminal of the subnet's group.
		for (j = 0; j < i; j++)
		{
			if (pcModel->GetTerminal(j)->pcSubnet == psTerminal->pcSubnet)
			{
				break;
			}
		}
		uiSubnet = j;
		if (uiSubnet == i)
		{
			aiSubnetGroups.SetValue(i, iGroup);
		}
		else if (aiSubnetGroups.GetValue(uiSubnet) != iGroup)
		{
			//Names the two terminals that aren't wired together.
			szFirst.Init(pcConverter->GetCircuit()->GetTypeName());
			szFirst.Append(": ");
			AppendKicadSchemLogicimPort(&szFirst, pcModel->GetTerminal(uiSubnet)->pcPortView);
			szThis.Init();
			AppendKicadSchemLogicimPort(&szThis, psTerminal->pcPortView);
			AssertString(szFirst.Text(), szThis.Text());
			szThis.Kill();
			szFirst.Kill();
		}
	}

	AssertKicadSchemLogicimNets(pcConverter, &apcPorts, uiTraces, &cParents, &cBits);

	aiSubnetGroups.Kill();
	apcGroupNets.Kill();
	cBits.Kill();
	cParents.Kill();
	apcPorts.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The converted Output/name.xml is the same, byte for byte, as the
// expected Input/Logicim/name.xml.
//
//////////////////////////////////////////////////////////////////////////
void AssertKicadSchemLogicimExpected(const char* szName)
{
	CChars	szExpected;
	CChars	szActual;

	szExpected.Init("Input" _FS_ "Logicim" _FS_);
	szExpected.Append(szName);
	szExpected.Append(".xml");
	szActual.Init("Output" _FS_);
	szActual.Append(szName);
	szActual.Append(".xml");
	AssertFile(szExpected.Text(), szActual.Text());
	szActual.Kill();
	szExpected.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Converts the schematic, checks its wiring and saves it as
// Output/name.xml, which must be the expected file and load back.
//
//////////////////////////////////////////////////////////////////////////
void AssertKicadSchemLogicimConverts(char* szName, size uiMinimumGates, size uiMinimumPlaceholders, const char* szFirstGate, char* szText = NULL, size uiPowers = 0, size uiSplitters = 0, size uiBoardPins = 0)
{
	CKicadSchemFile					cFile;
	CKicadSchemNetlist				cNetlist;
	Ptr<CCircuitFonts>				pFonts;
	CCircuitViews					cCircuits;
	CCircuitViews					cLoaded;
	CKicadSchemLogicimConverter		cConverter;
	CChars							szPath;
	CFileUtil						cFileUtil;
	CCircuitView*					pcLoaded;
	CChars							szUnconnected;
	size							i;
	SKicadSchemLogicimConnection*	psConnection;
	SKicadSchemLogicimCounts*		psCounts;
	CKicadSchemLogicimModel*		pcModel;

	ObjectsInit();
	pFonts = LoadCircuitFonts(KICAD_SCHEM_LOGICIM_FONTS, CCO_Unknown);
	AssertTrue(pFonts->HasFamilies());
	ORoot()->Add(pFonts);

	szPath.Init("Input" _FS_);
	szPath.Append(szName);
	szPath.Append(".kicad_sch");
	cFile.Init();
	if (szText == NULL)
	{
		AssertTrue(cFile.Load(szPath.Text()));
	}
	else
	{
		AssertTrue(cFile.Import(szText, strlen(szText), szPath.Text()));
	}
	cNetlist.Init(&cFile);
	AssertTrue(cNetlist.Build());

	cCircuits.Init();
	cConverter.Init(&cFile, &cNetlist, &cCircuits, &pFonts);
	AssertTrue(cConverter.Convert(szName));
	psCounts = cConverter.GetCounts();
	pcModel = cConverter.GetModel();
	AssertTrue(psCounts->uiGates >= uiMinimumGates);
	AssertTrue(psCounts->uiPlaceholders >= uiMinimumPlaceholders);
	AssertSize(uiBoardPins, psCounts->uiBoardPins);
	if (szText == NULL)
	{
		AssertTrue(pcModel->NumConnections() > 0);
	}
	AssertSize(0, psCounts->uiOverlaps);
	AssertSize(uiPowers, psCounts->uiPowers);
	AssertSize(uiSplitters, psCounts->uiSplitters);
	AssertTrue(psCounts->uiExcessKnotsAfter <= psCounts->uiExcessKnotsBefore);
	if (szFirstGate != NULL)
	{
		AssertNotNull(cConverter.GetCircuit()->FindComponent(szFirstGate));
	}

	cFileUtil.MakeDir("Output");
	szPath.Kill();
	szPath.Init("Output" _FS_);
	szPath.Append(szName);
	szPath.Append(".xml");
	AssertTrue(SaveCircuitsFile(&cCircuits, cConverter.GetCircuit(), NULL, szPath.Text()));
	AssertKicadSchemLogicimExpected(szName);

	szUnconnected.Init();
	for (i = 0; i < pcModel->NumConnections(); i++)
	{
		psConnection = pcModel->GetConnection(i);
		if (!psConnection->bConnected)
		{
			AppendKicadSchemLogicimPort(&szUnconnected, pcModel->GetTerminal(psConnection->uiFrom)->pcPortView);
			szUnconnected.Append(" to ");
			AppendKicadSchemLogicimPort(&szUnconnected, pcModel->GetTerminal(psConnection->uiTo)->pcPortView);
			szUnconnected.Append("; ");
		}
	}
	AssertString("", szUnconnected.Text());
	szUnconnected.Kill();
	AssertSize(0, psCounts->uiUnconnected);
	AssertKicadSchemLogicimWired(&cConverter);

	cLoaded.Init();
	AssertTrue(LoadCircuitsFile(&cLoaded, szName, NULL, NULL, szPath.Text()));
	AssertSize(cCircuits.NumCircuits(), cLoaded.NumCircuits());
	pcLoaded = cLoaded.Get(szName);
	AssertNotNull(pcLoaded);
	AssertSize(cConverter.GetCircuit()->NumComponents(), pcLoaded->NumComponents());
	AssertSize(cConverter.GetCircuit()->NumTraces(), pcLoaded->NumTraces());
	cLoaded.Kill();

	cConverter.Kill();
	cCircuits.Kill();
	cNetlist.Kill();
	cFile.Kill();
	szPath.Kill();

	ORoot()->Remove(pFonts);
	pFonts = NULL;
	ORoot()->RemoveAll();
	ObjectsFlush();
	ObjectsKill(false);
}


//////////////////////////////////////////////////////////////////////////
//
// How many times szText is in the saved circuit.
//
//////////////////////////////////////////////////////////////////////////
void AssertKicadSchemLogicimAttributes(char* szName, char* szText, int iExpected)
{
	CTextFile	cFile;
	CChars		szPath;
	int			iCount;
	char*		sz;

	szPath.Init("Output" _FS_);
	szPath.Append(szName);
	szPath.Append(".xml");
	cFile.Init();
	AssertTrue(cFile.Read(szPath.Text()));
	iCount = 0;
	for (sz = strstr(cFile.Text(), szText); sz != NULL; sz = strstr(sz + 1, szText))
	{
		iCount++;
	}
	AssertInt(iExpected, iCount);
	cFile.Kill();
	szPath.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// How many of the element the converted Output/name.xml has.
//
//////////////////////////////////////////////////////////////////////////
void AssertKicadSchemLogicimElements(char* szName, char* szElement, int iExpected)
{
	CTextFile	cFile;
	CChars		szPath;
	CChars		szTag;
	int			iCount;
	char*		sz;

	szPath.Init("Output" _FS_);
	szPath.Append(szName);
	szPath.Append(".xml");
	cFile.Init();
	AssertTrue(cFile.Read(szPath.Text()));
	szTag.Init("<");
	szTag.Append(szElement);
	szTag.Append(' ');
	iCount = 0;
	for (sz = strstr(cFile.Text(), szTag.Text()); sz != NULL; sz = strstr(sz + 1, szTag.Text()))
	{
		iCount++;
	}
	AssertInt(iExpected, iCount);
	szTag.Kill();
	cFile.Kill();
	szPath.Kill();
}


//A 5V regulator whose output is labelled VCC, so it reaches the hidden VCC pin of a 74LVC1G04, with a ground on only the
//regulator's ground pin.
char gszKicadSchemRegulatorTestFile[] =
	"(kicad_sch (version 20250114) (generator \"eeschema\") (uuid \"root\") (paper \"A4\")\n"
	"	(lib_symbols\n"
	"		(symbol \"Regulator_Linear:Test5V\" (property \"Reference\" \"U\") (property \"Value\" \"Test5V\")\n"
	"			(symbol \"Test5V_1_1\"\n"
	"				(pin power_in line (at -7.62 0 0) (length 2.54) (name \"VIn\") (number \"1\"))\n"
	"				(pin power_out line (at 7.62 0 180) (length 2.54) (name \"5VOut\") (number \"3\"))\n"
	"				(pin power_in line (at 0 -7.62 90) (length 2.54) (name \"GND\") (number \"2\"))))\n"
	"		(symbol \"Nexperia:74LVC1G04\" (property \"Reference\" \"U\") (property \"Value\" \"74LVC1G04\")\n"
	"			(symbol \"74LVC1G04_1_1\"\n"
	"				(pin input line (at -5.08 0 0) (length 2.54) (name \"A\") (number \"2\"))\n"
	"				(pin output line (at 5.08 0 180) (length 2.54) (name \"Y\") (number \"4\"))\n"
	"				(pin power_in line (at 0 5.08 270) (length 2.54) (hide yes) (name \"VCC\") (number \"5\"))\n"
	"				(pin power_in line (at 0 -5.08 90) (length 2.54) (hide yes) (name \"GND\") (number \"3\"))))\n"
	"		(symbol \"power:GND\" (power) (property \"Reference\" \"#PWR\") (property \"Value\" \"GND\")\n"
	"			(symbol \"GND_1_1\" (pin power_in line (at 0 0 270) (length 0) (hide yes) (name \"GND\") (number \"1\")))))\n"
	"	(symbol (lib_id \"Regulator_Linear:Test5V\") (at 50.8 50.8 0) (unit 1) (uuid \"u1\") (property \"Reference\" \"U1\") (property \"Value\" \"Test5V\"))\n"
	"	(symbol (lib_id \"Nexperia:74LVC1G04\") (at 101.6 50.8 0) (unit 1) (uuid \"u2\") (property \"Reference\" \"U2\") (property \"Value\" \"74LVC1G04\"))\n"
	"	(symbol (lib_id \"power:GND\") (at 50.8 58.42 0) (unit 1) (uuid \"p1\") (property \"Reference\" \"#PWR01\") (property \"Value\" \"GND\"))\n"
	"	(wire (pts (xy 58.42 50.8) (xy 66.04 50.8)) (uuid \"w1\"))\n"
	"	(label \"VCC\" (at 66.04 50.8 0) (uuid \"l1\"))\n"
	")\n";


//A 5V regulator drawn as KiCad schematics often have it: a +12V power symbol on its input, a +5V power symbol on its
//output and a ground on its ground pin.
char gszKicadSchemRegulatorPowerSymbolsTestFile[] =
	"(kicad_sch (version 20250114) (generator \"eeschema\") (uuid \"root\") (paper \"A4\")\n"
	"	(lib_symbols\n"
	"		(symbol \"Regulator_Linear:L7805\" (property \"Reference\" \"U\") (property \"Value\" \"L7805\")\n"
	"			(symbol \"L7805_1_1\"\n"
	"				(pin power_in line (at -7.62 0 0) (length 2.54) (name \"IN\") (number \"1\"))\n"
	"				(pin power_out line (at 7.62 0 180) (length 2.54) (name \"OUT\") (number \"3\"))\n"
	"				(pin power_in line (at 0 -7.62 90) (length 2.54) (name \"GND\") (number \"2\"))))\n"
	"		(symbol \"power:+12V\" (power) (property \"Reference\" \"#PWR\") (property \"Value\" \"+12V\")\n"
	"			(symbol \"+12V_1_1\" (pin power_in line (at 0 0 90) (length 0) (hide yes) (name \"+12V\") (number \"1\"))))\n"
	"		(symbol \"power:+5V\" (power) (property \"Reference\" \"#PWR\") (property \"Value\" \"+5V\")\n"
	"			(symbol \"+5V_1_1\" (pin power_in line (at 0 0 90) (length 0) (hide yes) (name \"+5V\") (number \"1\"))))\n"
	"		(symbol \"power:GND\" (power) (property \"Reference\" \"#PWR\") (property \"Value\" \"GND\")\n"
	"			(symbol \"GND_1_1\" (pin power_in line (at 0 0 270) (length 0) (hide yes) (name \"GND\") (number \"1\")))))\n"
	"	(symbol (lib_id \"Regulator_Linear:L7805\") (at 50.8 50.8 0) (unit 1) (uuid \"u1\") (property \"Reference\" \"U1\") (property \"Value\" \"L7805\"))\n"
	"	(symbol (lib_id \"power:+12V\") (at 43.18 50.8 0) (unit 1) (uuid \"p1\") (property \"Reference\" \"#PWR01\") (property \"Value\" \"+12V\"))\n"
	"	(symbol (lib_id \"power:+5V\") (at 58.42 50.8 0) (unit 1) (uuid \"p2\") (property \"Reference\" \"#PWR02\") (property \"Value\" \"+5V\"))\n"
	"	(symbol (lib_id \"power:GND\") (at 50.8 58.42 0) (unit 1) (uuid \"p3\") (property \"Reference\" \"#PWR03\") (property \"Value\" \"GND\"))\n"
	")\n";


//Gates with their inputs tied by labels: U1's to 5V and GNDb, U2's to GNDb and GND_{OUT1}, U3's to VCCIO and U4's to
//GND_{A} EN.  5V, GND_{OUT1} and VCCIO are supplies; GNDb (a net of two parts, joined by tunnels) and GND_{A} EN
//aren't.
char gszKicadSchemSupplyLabelTestFile[] =
	"(kicad_sch (version 20250114) (generator \"eeschema\") (uuid \"root\") (paper \"A4\")\n"
	"	(lib_symbols\n"
	"		(symbol \"Nexperia:74LVC1G08\" (property \"Reference\" \"U\") (property \"Value\" \"74LVC1G08\")\n"
	"			(symbol \"74LVC1G08_1_1\"\n"
	"				(pin input line (at -5.08 1.27 0) (length 2.54) (name \"A\") (number \"1\"))\n"
	"				(pin input line (at -5.08 -1.27 0) (length 2.54) (name \"B\") (number \"2\"))\n"
	"				(pin output line (at 5.08 0 180) (length 2.54) (name \"Y\") (number \"4\"))\n"
	"				(pin power_in line (at 0 5.08 270) (length 2.54) (hide yes) (name \"VCC\") (number \"5\"))\n"
	"				(pin power_in line (at 0 -5.08 90) (length 2.54) (hide yes) (name \"GND\") (number \"3\"))))\n"
	"		(symbol \"Nexperia:74LVC1G04\" (property \"Reference\" \"U\") (property \"Value\" \"74LVC1G04\")\n"
	"			(symbol \"74LVC1G04_1_1\"\n"
	"				(pin input line (at -5.08 0 0) (length 2.54) (name \"A\") (number \"2\"))\n"
	"				(pin output line (at 5.08 0 180) (length 2.54) (name \"Y\") (number \"4\"))\n"
	"				(pin power_in line (at 0 5.08 270) (length 2.54) (hide yes) (name \"VCC\") (number \"5\"))\n"
	"				(pin power_in line (at 0 -5.08 90) (length 2.54) (hide yes) (name \"GND\") (number \"3\")))))\n"
	"	(symbol (lib_id \"Nexperia:74LVC1G08\") (at 100 50 0) (unit 1) (uuid \"u1\") (property \"Reference\" \"U1\") (property \"Value\" \"74LVC1G08\"))\n"
	"	(symbol (lib_id \"Nexperia:74LVC1G08\") (at 100 80 0) (unit 1) (uuid \"u2\") (property \"Reference\" \"U2\") (property \"Value\" \"74LVC1G08\"))\n"
	"	(symbol (lib_id \"Nexperia:74LVC1G04\") (at 100 110 0) (unit 1) (uuid \"u3\") (property \"Reference\" \"U3\") (property \"Value\" \"74LVC1G04\"))\n"
	"	(symbol (lib_id \"Nexperia:74LVC1G04\") (at 100 140 0) (unit 1) (uuid \"u4\") (property \"Reference\" \"U4\") (property \"Value\" \"74LVC1G04\"))\n"
	"	(wire (pts (xy 94.92 48.73) (xy 87.3 48.73)) (uuid \"w1\"))\n"
	"	(label \"5V\" (at 87.3 48.73 180) (uuid \"l1\"))\n"
	"	(wire (pts (xy 94.92 51.27) (xy 87.3 51.27)) (uuid \"w2\"))\n"
	"	(label \"GNDb\" (at 87.3 51.27 180) (uuid \"l2\"))\n"
	"	(wire (pts (xy 94.92 78.73) (xy 87.3 78.73)) (uuid \"w3\"))\n"
	"	(label \"GNDb\" (at 87.3 78.73 180) (uuid \"l3\"))\n"
	"	(wire (pts (xy 94.92 81.27) (xy 87.3 81.27)) (uuid \"w4\"))\n"
	"	(label \"GND_{OUT1}\" (at 87.3 81.27 180) (uuid \"l4\"))\n"
	"	(wire (pts (xy 94.92 110) (xy 87.3 110)) (uuid \"w5\"))\n"
	"	(label \"VCCIO\" (at 87.3 110 180) (uuid \"l5\"))\n"
	"	(wire (pts (xy 94.92 140) (xy 87.3 140)) (uuid \"w6\"))\n"
	"	(label \"GND_{A} EN\" (at 87.3 140 180) (uuid \"l6\"))\n"
	")\n";


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicimConvert(void)
{
	//Its ground is on no wire, only the hidden power pins of the 74HC00 (which has implied power), so it isn't made.
	AssertKicadSchemLogicimConverts("Importer Test", 2, 0, "U1", gszKicadSchemTestFile, 0);
	//Its VCC symbol is on no wire, only U1's hidden VCC pin, so it isn't made.
	AssertKicadSchemLogicimConverts("Netlist Test", 0, 1, NULL, gszKicadSchemNetlistTestFile, 0);
	AssertKicadSchemLogicimConverts("Bus Test", 0, 2, NULL, gszKicadSchemBusTestFile, 0, 3);
	//The boards name their supplies with labels: a supply for each of those nets that has a part drawn.
	AssertKicadSchemLogicimConverts("Clock Oscillator", 0, 0, NULL, NULL, 2, 0, 4);
	AssertKicadSchemLogicimConverts("Clock Hold V1 to V2", 0, 2, NULL, NULL, 3, 1, 25);
	AssertKicadSchemLogicimConverts("LSF0204", 0, 1, NULL, NULL, 3);
	AssertKicadSchemLogicimConverts("LED Display", 0, 0, NULL, NULL, 2);
	//Its L7805 is a supply on its output's rail, fed from its input's.
	AssertKicadSchemLogicimConverts("LCD Dual 7 Segment Tester", 0, 1, NULL, NULL, 2, 0, 9);
	//Its three regulators are supplies on their outputs' rails, fed from their inputs'.
	AssertKicadSchemLogicimConverts("Power and Reset", 0, 0, NULL, NULL, 2, 0, 32);
	//Its AP7365 is a 3.3V supply fed from the 5V rail.
	AssertKicadSchemLogicimConverts("HCP65 MPU NMI", 10, 0, "IC8", NULL, 2, 0, 25);
	//Its three 74LVC273s are registers with a master reset, so no chip on it is left a placeholder.
	AssertKicadSchemLogicimConverts("HCP65 Device Reset", 0, 0, NULL, NULL, 2, 2, 33);
	//Its AP7365 is a 3.3V supply fed from the 5V rail.
	AssertKicadSchemLogicimConverts("Triple MPU Clock Generator", 8, 0, NULL, NULL, 2, 0, 53);
	//Its AP7365 is a 3.3V supply fed from the 5V rail.
	AssertKicadSchemLogicimConverts("Flags Enable Interrupt", 0, 0, NULL, NULL, 2, 4, 26);
	//Its LD1117S50C is a 5V supply fed from the 12V rail.
	AssertKicadSchemLogicimConverts("UART Board", 0, 1, NULL, NULL, 3, 10, 90);
	//Its wires don't all fit between its parts until room is made for them (CKicadSchemLogicimPlacer::MakeRoom).
	AssertKicadSchemLogicimConverts("Main Memory Small Enable", 2, 0, NULL, NULL, 2, 0, 25);
	//Its connector's labels are on the nets its buses' splitters join to its boards, so each splitter needs a track for
	//each of them between it and its board's pins (CKicadSchemLogicimPlacer::CountSplitterTees).
	AssertKicadSchemLogicimConverts("Default Board", 0, 2, NULL, NULL, 3, 4, 90);
	//Its two chips are on the same two buses, that only labels make: a tunnel at each port, and a splitter off each bus
	//for its board pins.
	AssertKicadSchemLogicimConverts("Register 8bit with IO", 0, 0, NULL, NULL, 2, 2, 26);
	//Two of its chips have their lines on a bus in its order and two have them reversed, which keep a pin for each.
	AssertKicadSchemLogicimConverts("Counter 16bit with IO", 0, 0, NULL, NULL, 2, 16, 34);

	//A 74 series part drawn as units is units, and drawn whole is a package.
	AssertKicadSchemLogicimElements("HCP65 MPU NMI", "Logic74Unit", 15);
	AssertKicadSchemLogicimElements("HCP65 MPU NMI", "Logic74Package", 6);
	AssertKicadSchemLogicimElements("HCP65 Device Reset", "Logic74Package", 5);
	AssertKicadSchemLogicimAttributes("HCP65 Device Reset", "partType=\"273\"", 3);
	//Their pins are where the symbol has them: the reset and clock above the data.  One's data and outputs are each a
	//bus's lines in order, so they are a port each, where the middle of their pins was.
	AssertKicadSchemLogicimAttributes("HCP65 Device Reset", "pinLayout=\"CP=L2,D0=L4,D1=L6,D2=L8,D3=L10,D4=L12,D5=L14,D6=L16,D7=L18,Q0=R4,Q1=R6,Q2=R8,Q3=R10,Q4=R12,Q5=R14,Q6=R16,Q7=R18,MR=L0\"", 2);
	AssertKicadSchemLogicimAttributes("HCP65 Device Reset", "singlePins=\"false\" pinLayout=\"D=L10,Q=R10,CP=L2,MR=L0\"", 1);
	AssertKicadSchemLogicimAttributes("Register 8bit with IO", "singlePins=\"false\"", 2);
	AssertKicadSchemLogicimAttributes("Register 8bit with IO", "<Tunnel name=\"D[0..7]\"", 3);
	AssertKicadSchemLogicimAttributes("Register 8bit with IO", "<Tunnel name=\"Q[0..7]\"", 3);
	AssertKicadSchemLogicimAttributes("Counter 16bit with IO", "singlePins=\"false\"", 2);
	AssertKicadSchemLogicimElements("HCP65 Device Reset", "SubcircuitInstance", 0);
	AssertKicadSchemLogicimElements("Flags Enable Interrupt", "Logic74Unit", 11);
	AssertKicadSchemLogicimElements("Flags Enable Interrupt", "Logic74Package", 3);
	AssertKicadSchemLogicimElements("Triple MPU Clock Generator", "Logic74Package", 3);
	AssertKicadSchemLogicimElements("Triple MPU Clock Generator", "Logic74Unit", 14);

	//Its voltage regulators are Regulators, their IN and GND wired: the L7812 to the 18V input's label's supply, the
	//LD1117S50C and LD1117S33C to the L7812's 12V.  The only plain supply is 18V.  Its DS1813 is a reset supervisor on
	//the 5V rail.
	AssertKicadSchemLogicimElements("Power and Reset", "PositivePower", 1);
	AssertKicadSchemLogicimAttributes("Power and Reset", "<PositivePower name=\"18V\"", 1);
	AssertKicadSchemLogicimElements("Power and Reset", "Regulator", 3);
	AssertKicadSchemLogicimAttributes("Power and Reset", "rail=\"12V\" voltage=\"12\" dropout=\"2\" part=\"L7812ACD2T-TR\"", 1);
	AssertKicadSchemLogicimAttributes("Power and Reset", "part=\"LD1117S", 2);
	AssertKicadSchemLogicimAttributes("Power and Reset", "feedRail", 0);
	AssertKicadSchemLogicimAttributes("Power and Reset", "<ResetSupervisor name=\"IC3\"", 1);
	AssertKicadSchemLogicimAttributes("Power and Reset", "vccRail=\"5V\" gndRail=\"GND\" tripVoltage=\"4.3499999\"", 1);

	//A supply for each net a label names as one, and an ordinary net for the names like them.
	AssertKicadSchemLogicimConverts("Supply Label Test", 4, 0, "U1", gszKicadSchemSupplyLabelTestFile, 3);
	AssertKicadSchemLogicimElements("Supply Label Test", "PositivePower", 2);
	AssertKicadSchemLogicimAttributes("Supply Label Test", "<PositivePower name=\"5V\"", 1);
	AssertKicadSchemLogicimAttributes("Supply Label Test", "<PositivePower name=\"VCCIO\"", 1);
	AssertKicadSchemLogicimAttributes("Supply Label Test", "voltage=\"5\"", 2);
	AssertKicadSchemLogicimElements("Supply Label Test", "Ground", 1);
	AssertKicadSchemLogicimAttributes("Supply Label Test", "<Ground name=\"GND_{OUT1}\"", 1);
	AssertKicadSchemLogicimElements("Supply Label Test", "Tunnel", 2);
	AssertKicadSchemLogicimAttributes("Supply Label Test", "<Tunnel name=\"GNDb\"", 2);
	AssertKicadSchemLogicimAttributes("Supply Label Test", "GND_{A} EN", 0);

	//A regulator is a Regulator on its output's rail, VCC, wired to the VCC label's tunnel.  Nothing is on its input, so
	//its IN is wired to nothing and it stays off: its feed isn't implied.  The IC it powers is on the VCC and GND rails,
	//and the ground, on only the regulator's ground pin, is made: it's on the GND rail, which the IC's hidden GND pin
	//joins.  The IC still has the regulator's voltage as its implied Vcc.
	AssertKicadSchemLogicimConverts("Regulator Test", 1, 0, NULL, gszKicadSchemRegulatorTestFile, 1);
	AssertKicadSchemLogicimElements("Regulator Test", "PositivePower", 0);
	AssertKicadSchemLogicimElements("Regulator Test", "Regulator", 1);
	AssertKicadSchemLogicimAttributes("Regulator Test", "<Regulator name=\"U1\"", 1);
	AssertKicadSchemLogicimAttributes("Regulator Test", "rail=\"VCC\" voltage=\"5\" dropout=\"1\" part=\"Test5V\"", 1);
	AssertKicadSchemLogicimElements("Regulator Test", "Ground", 1);
	AssertKicadSchemLogicimElements("Regulator Test", "Tunnel", 1);
	AssertKicadSchemLogicimAttributes("Regulator Test", "vccRail=\"VCC\" gndRail=\"GND\"", 1);
	AssertKicadSchemLogicimAttributes("Regulator Test", "impliedVCC=\"5", 1);

	//A power symbol on a regulator's output only names it: it's a tunnel, and the Regulator, its IN wired to the +12V
	//power symbol's supply and its GND to the ground, is the net's only supply.
	AssertKicadSchemLogicimConverts("Regulator Power Symbols Test", 0, 0, NULL, gszKicadSchemRegulatorPowerSymbolsTestFile, 2);
	AssertKicadSchemLogicimElements("Regulator Power Symbols Test", "Regulator", 1);
	AssertKicadSchemLogicimAttributes("Regulator Power Symbols Test", "<Regulator name=\"U1\"", 1);
	AssertKicadSchemLogicimAttributes("Regulator Power Symbols Test", "rail=\"+5V\" voltage=\"5\"", 1);
	AssertKicadSchemLogicimElements("Regulator Power Symbols Test", "PositivePower", 1);
	AssertKicadSchemLogicimAttributes("Regulator Power Symbols Test", "<PositivePower name=\"+12V\"", 1);
	AssertKicadSchemLogicimElements("Regulator Power Symbols Test", "Ground", 1);
	AssertKicadSchemLogicimAttributes("Regulator Power Symbols Test", "<Tunnel name=\"+5V\"", 1);
}


//////////////////////////////////////////////////////////////////////////
//
// The board's circuit pin for its connector's pin, and that it's the
// instance's pin szPinName.
//
//////////////////////////////////////////////////////////////////////////
void AssertKicadSchemBoardPin(CKicadSchemBoard* pcBoard, size uiSymbolPins, const char* szConnector, const char* szNumber, CSubcircuitInstanceView* pcInstance, const char* szPinName)
{
	CKicadSchemBoardConnector*	pcConnector;
	CPinView*					pcPin;

	pcConnector = pcBoard->FindConnector(uiSymbolPins);
	AssertNotNull(pcConnector);
	AssertString(szConnector, pcConnector->GetReference());
	pcPin = pcConnector->GetPin(szNumber);
	AssertNotNull(pcPin);
	AssertString(szPinName, pcPin->GetName());
	AssertNotNull(pcInstance->GetPin(pcPin));
}


//What an import told its progress, in order.
class CKicadSchemTestProgress : public CKicadSchemImportProgress
{
public:
	CArrayChars		maszBoards;
	CArrayChars		maszStages;
	CArrayInt		maiSteps;
	size			muiBadTotals;

	void	Init(void) { maszBoards.Init(); maszStages.Init(); maiSteps.Init(); muiBadTotals = 0; }
	void	Kill(void) { maiSteps.Kill(); maszStages.Kill(); maszBoards.Kill(); }
	void	Progress(const char* szBoard, const char* szStage, size uiStep, size uiSteps) override
	{
		maszBoards.Add((char*)szBoard);
		maszStages.Add((char*)szStage);
		maiSteps.Add((int)uiStep);
		muiBadTotals += (uiSteps != KICAD_SCHEM_IMPORT_STEPS) ? 1 : 0;
	}
};


//////////////////////////////////////////////////////////////////////////
//
// The progress told: the Audio Board read first, every board read and
// done with its steps in order, the boards drawn on the Audio Board built
// (as far as their wires are found) while its parts are made, and no
// circuit placed until every one has been built.
//
//////////////////////////////////////////////////////////////////////////
static void AssertKicadSchemImportProgress(CKicadSchemTestProgress* pcProgress, CKicadSchemBoardImporter* pcImporter)
{
	size		i;
	size		j;
	const char*	szBoard;
	int			iLast;
	bool		bRead;
	bool		bDone;
	size		uiPartsAt;
	size		uiBusesAt;
	size		uiInner;
	size		uiLastWires;
	size		uiFirstPlace;
	CChars		szProblems;

	AssertTrue(pcProgress->maszBoards.NumElements() > 0);
	AssertSize(0, pcProgress->muiBadTotals);
	AssertString("Audio Board", pcProgress->maszBoards.GetText(0));
	AssertInt(KICAD_SCHEM_IMPORT_STEP_READ, pcProgress->maiSteps.GetValue(0));
	AssertString("Reading", pcProgress->maszStages.GetText(0));
	AssertInt(KICAD_SCHEM_IMPORT_STEP_DONE, pcProgress->maiSteps.GetValue(pcProgress->maiSteps.NumElements() - 1));

	szProblems.Init();
	for (j = 0; j < pcImporter->NumBoards(); j++)
	{
		szBoard = pcImporter->GetBoard(j)->GetCircuit()->GetTypeName();
		iLast = -1;
		bRead = false;
		bDone = false;
		for (i = 0; i < pcProgress->maszBoards.NumElements(); i++)
		{
			if (StringCompare(pcProgress->maszBoards.GetText(i), szBoard) != 0)
			{
				continue;
			}
			if (pcProgress->maiSteps.GetValue(i) < iLast)
			{
				szProblems.Append(szBoard);
				szProblems.Append(" went back; ");
			}
			iLast = pcProgress->maiSteps.GetValue(i);
			bRead |= (iLast == KICAD_SCHEM_IMPORT_STEP_READ);
			bDone |= (iLast == KICAD_SCHEM_IMPORT_STEP_DONE);
		}
		if (!bRead || !bDone)
		{
			szProblems.Append(szBoard);
			szProblems.Append(" wasn't read and done; ");
		}
	}
	AssertString("", szProblems.Text());
	szProblems.Kill();

	//The other boards are built between the Audio Board's parts and buses steps.
	uiPartsAt = MAX_SIZE;
	uiBusesAt = MAX_SIZE;
	for (i = 0; i < pcProgress->maszBoards.NumElements(); i++)
	{
		if (StringCompare(pcProgress->maszBoards.GetText(i), "Audio Board") == 0)
		{
			if (pcProgress->maiSteps.GetValue(i) == KICAD_SCHEM_IMPORT_STEP_PARTS)
			{
				uiPartsAt = i;
			}
			else if (pcProgress->maiSteps.GetValue(i) == KICAD_SCHEM_IMPORT_STEP_BUSES)
			{
				uiBusesAt = i;
			}
		}
	}
	AssertTrue((uiPartsAt != MAX_SIZE) && (uiBusesAt != MAX_SIZE) && (uiPartsAt < uiBusesAt));
	uiInner = 0;
	for (i = uiPartsAt + 1; i < uiBusesAt; i++)
	{
		uiInner += (pcProgress->maiSteps.GetValue(i) == KICAD_SCHEM_IMPORT_STEP_WIRES) ? 1 : 0;
	}
	AssertSize(pcImporter->NumBoards() - 1, uiInner);

	//Every circuit is built before any is laid out.
	uiLastWires = 0;
	uiFirstPlace = MAX_SIZE;
	for (i = 0; i < pcProgress->maiSteps.NumElements(); i++)
	{
		if (pcProgress->maiSteps.GetValue(i) == KICAD_SCHEM_IMPORT_STEP_WIRES)
		{
			uiLastWires = i;
		}
		else if ((pcProgress->maiSteps.GetValue(i) == KICAD_SCHEM_IMPORT_STEP_PLACE) && (uiFirstPlace == MAX_SIZE))
		{
			uiFirstPlace = i;
		}
	}
	AssertTrue(uiLastWires < uiFirstPlace);
}


#define TEST_KICAD_SCHEM_JOBS	32


//Each job on a thread of its own, started as it's given: Wait joins them.
class CKicadSchemTestJobs : public CJobs
{
public:
	CNativeThread	macThreads[TEST_KICAD_SCHEM_JOBS];
	int				miThreads;

	void Init(void) { miThreads = 0; }
	void Run(JobFunction fJob, void* pvData) override
	{
		macThreads[miThreads].Init();
		macThreads[miThreads].Start(fJob, pvData);
		miThreads++;
	}
	void Wait(void) override
	{
		int	i;

		for (i = 0; i < miThreads; i++)
		{
			macThreads[i].Join();
			macThreads[i].Kill();
		}
		miThreads = 0;
	}
	int NumThreads(void) override { return TEST_KICAD_SCHEM_JOBS; }
};


//////////////////////////////////////////////////////////////////////////
//
// The boards' circuits laid out each on a thread of its own, all at once
// (Begin, IsDone and End), are the circuits laid out one after another on
// this thread: saved, the same file byte for byte as the one expected of
// TestKicadSchemLogicimBoards.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicimBoardsJobs(void)
{
	Ptr<CCircuitFonts>			pFonts;
	CKicadSchemTestJobs			cJobs;
	CKicadPathVariables			cVariables;
	CCircuitViews				cCircuits;
	CKicadSchemBoardImporter	cImporter;
	CCircuitView*				pcTop;
	CFileUtil					cFileUtil;

	ObjectsInit();
	pFonts = LoadCircuitFonts(KICAD_SCHEM_LOGICIM_FONTS, CCO_Unknown);
	ORoot()->Add(pFonts);

	cJobs.Init();
	InitKicadSchemTestVariables(&cVariables);
	cCircuits.Init();
	cImporter.Init(&cCircuits, &pFonts, &cVariables);
	cImporter.SetJobs(&cJobs);
	AssertTrue(cImporter.IsDone());
	AssertTrue(cImporter.Begin("${_658_COMPUTER_}/Kicad/Computer/Audio/Audio Board/Audio Board.kicad_sch"));
	while (!cImporter.IsDone())
	{
		ThreadSleep(1);
	}
	pcTop = cImporter.End();
	cJobs.Wait();  //Its threads have done their jobs: they are joined.
	AssertNotNull(pcTop);
	AssertNull(cImporter.End());
	AssertSize(13, cImporter.NumBoards());

	cFileUtil.MakeDir("Output");
	AssertTrue(SaveCircuitsFile(&cCircuits, pcTop, NULL, "Output" _FS_ "Audio Board Jobs.xml"));
	AssertFile("Input" _FS_ "Logicim" _FS_ "Audio Board.xml", "Output" _FS_ "Audio Board Jobs.xml");

	cImporter.Kill();
	cCircuits.Kill();
	cVariables.Kill();
	ORoot()->Remove(pFonts);
	pFonts = NULL;
	ORoot()->RemoveAll();
	ObjectsFlush();
	ObjectsKill(false);
}


//What an import told its progress, the import cancelled as it's told the first circuit is being placed.
class CKicadSchemTestCancel : public CKicadSchemTestProgress
{
public:
	CKicadSchemBoardImporter*	mpcImporter;

	void	Init(CKicadSchemBoardImporter* pcImporter) { CKicadSchemTestProgress::Init(); mpcImporter = pcImporter; }
	void	Progress(const char* szBoard, const char* szStage, size uiStep, size uiSteps) override
	{
		CKicadSchemTestProgress::Progress(szBoard, szStage, uiStep, uiSteps);
		if (uiStep == KICAD_SCHEM_IMPORT_STEP_PLACE)
		{
			mpcImporter->Cancel();
		}
	}
};


//////////////////////////////////////////////////////////////////////////
//
// An import cancelled stops at each circuit's next step and gives no
// circuit.  Cancelled as the first circuit laid out is first placed: every
// board has been read and built by then, that circuit is placed the once
// and no more, and none of the others is placed at all.  Cancelled from
// this thread while the boards' own threads lay them out: End doesn't wait
// for the layouts to finish, only to stop.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicimBoardsCancelled(void)
{
	Ptr<CCircuitFonts>			pFonts;
	CKicadSchemTestJobs			cJobs;
	CKicadPathVariables			cVariables;
	CCircuitViews				cCircuits;
	CKicadSchemBoardImporter	cImporter;
	CKicadSchemTestCancel		cProgress;
	size						i;
	size						uiRead;
	size						uiPlaced;
	size						uiAfter;

	ObjectsInit();
	pFonts = LoadCircuitFonts(KICAD_SCHEM_LOGICIM_FONTS, CCO_Unknown);
	ORoot()->Add(pFonts);
	InitKicadSchemTestVariables(&cVariables);

	cCircuits.Init();
	cImporter.Init(&cCircuits, &pFonts, &cVariables);
	cProgress.Init(&cImporter);
	cImporter.SetProgress(&cProgress);
	AssertFalse(cImporter.IsCancelled());
	AssertNull(cImporter.Import("${_658_COMPUTER_}/Kicad/Computer/Audio/Audio Board/Audio Board.kicad_sch"));
	AssertTrue(cImporter.IsCancelled());
	AssertTrue(cImporter.IsDone());
	AssertSize(13, cImporter.NumBoards());
	uiRead = 0;
	uiPlaced = 0;
	uiAfter = 0;
	for (i = 0; i < cProgress.maiSteps.NumElements(); i++)
	{
		uiRead += (cProgress.maiSteps.GetValue(i) == KICAD_SCHEM_IMPORT_STEP_READ) ? 1 : 0;
		uiPlaced += (cProgress.maiSteps.GetValue(i) == KICAD_SCHEM_IMPORT_STEP_PLACE) ? 1 : 0;
		uiAfter += (cProgress.maiSteps.GetValue(i) > KICAD_SCHEM_IMPORT_STEP_PLACE) ? 1 : 0;
	}
	AssertSize(13, uiRead);
	AssertSize(1, uiPlaced);
	AssertSize(0, uiAfter);
	AssertInt(KICAD_SCHEM_IMPORT_STEP_PLACE, cProgress.maiSteps.GetValue(cProgress.maiSteps.NumElements() - 1));
	cImporter.Kill();
	cProgress.Kill();
	cCircuits.Kill();

	cJobs.Init();
	cCircuits.Init();
	cImporter.Init(&cCircuits, &pFonts, &cVariables);
	cImporter.SetJobs(&cJobs);
	AssertTrue(cImporter.Begin("${_658_COMPUTER_}/Kicad/Computer/Audio/Audio Board/Audio Board.kicad_sch"));
	cImporter.Cancel();
	AssertNull(cImporter.End());
	cJobs.Wait();
	AssertTrue(cImporter.IsDone());
	AssertTrue(cImporter.IsCancelled());
	AssertSize(13, cImporter.NumBoards());
	cImporter.Kill();
	cCircuits.Kill();

	cVariables.Kill();
	ORoot()->Remove(pFonts);
	pFonts = NULL;
	ORoot()->RemoveAll();
	ObjectsFlush();
	ObjectsKill(false);
}


//////////////////////////////////////////////////////////////////////////
//
// The Audio Board, with the boards drawn on it made from their own
// schematics (by their symbols' Schematic properties) and joined by pin
// number, each made once.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicimBoards(void)
{
	Ptr<CCircuitFonts>			pFonts;
	CKicadPathVariables			cVariables;
	CCircuitViews				cCircuits;
	CCircuitViews				cLoaded;
	CKicadSchemBoardImporter	cImporter;
	CCircuitView*				pcTop;
	CKicadSchemBoard*			pcBoard;
	CComponentView*				pcComponent;
	CSubcircuitInstanceView*	pcInstance;
	size						i;
	size						uiInstances;
	CFileUtil					cFileUtil;
	CChars						szProblems;
	CKicadSchemTestProgress		cProgress;

	ObjectsInit();
	pFonts = LoadCircuitFonts(KICAD_SCHEM_LOGICIM_FONTS, CCO_Unknown);
	ORoot()->Add(pFonts);

	InitKicadSchemTestVariables(&cVariables);
	cCircuits.Init();
	cImporter.Init(&cCircuits, &pFonts, &cVariables);
	cProgress.Init();
	cImporter.SetProgress(&cProgress);
	pcTop = cImporter.Import("${_658_COMPUTER_}/Kicad/Computer/Audio/Audio Board/Audio Board.kicad_sch");
	cImporter.SetProgress(NULL);
	AssertNotNull(pcTop);
	AssertString("Audio Board", pcTop->GetTypeName());
	AssertKicadSchemImportProgress(&cProgress, &cImporter);
	cProgress.Kill();

	//The Audio Board and the 12 boards on it, each once though Selector 12bit, Memory 32KB and Comparator 16bit are drawn twice.
	AssertSize(13, cImporter.NumBoards());
	szProblems.Init();
	for (i = 0; i < cImporter.NumBoards(); i++)
	{
		pcBoard = cImporter.GetBoard(i);
		AssertNotNull(pcBoard->GetCircuit());
		if ((pcBoard->GetCounts()->uiOverlaps != 0) || (pcBoard->GetCounts()->uiUnconnected != 0))
		{
			szProblems.Append(pcBoard->GetCircuit()->GetTypeName());
			szProblems.Append(": ");
			szProblems.Append(pcBoard->GetCounts()->uiOverlaps);
			szProblems.Append(" overlaps, ");
			szProblems.Append(pcBoard->GetCounts()->uiUnconnected);
			szProblems.Append(" unconnected; ");
		}
	}
	AssertString("", szProblems.Text());
	szProblems.Kill();
	pcBoard = cImporter.GetBoardForCircuit(pcTop);
	AssertSize(15, pcBoard->GetCounts()->uiBoards);

	uiInstances = 0;
	for (i = 0; i < pcTop->NumComponents(); i++)
	{
		pcComponent = pcTop->GetComponent(i);
		if (StringCompare(pcComponent->GetXMLName(), "Subcircuit") == 0)
		{
			pcInstance = (CSubcircuitInstanceView*)pcComponent;
			if (cImporter.GetBoardForCircuit(pcInstance->GetInstanceCircuitView()) != NULL)
			{
				uiInstances++;
			}
		}
	}
	AssertSize(15, uiInstances);

	//Joined by number: the Audio Board's symbol calls pin 7 Clk_Sel_{S1}, the Audio Clock's net is "Clock Select _{S1}".
	pcInstance = (CSubcircuitInstanceView*)pcTop->FindComponent("B13");
	AssertNotNull(pcInstance);
	AssertString("Audio Clock", pcInstance->GetInstanceCircuitView()->GetTypeName());
	pcBoard = cImporter.GetBoardForCircuit(pcInstance->GetInstanceCircuitView());
	AssertKicadSchemBoardPin(pcBoard, 32, "J2", "7", pcInstance, "Clock Select _{S1}");
	AssertKicadSchemBoardPin(pcBoard, 32, "J2", "6", pcInstance, "~{Reset}");
	AssertNull(pcBoard->FindConnector(32)->GetPin("1"));  //5V.
	AssertNull(pcBoard->FindConnector(32)->GetPin("5"));  //GND.

	//The Audio DAC's symbol is its 32 pin edge connector, J1, not its audio jack, J2.
	pcInstance = (CSubcircuitInstanceView*)pcTop->FindComponent("B9");
	AssertNotNull(pcInstance);
	pcBoard = cImporter.GetBoardForCircuit(pcInstance->GetInstanceCircuitView());
	AssertKicadSchemBoardPin(pcBoard, 32, "J1", "4", pcInstance, "~{Enable}");

	//Both Selector 12bits are instances of one circuit.
	AssertTrue(((CSubcircuitInstanceView*)pcTop->FindComponent("B3"))->GetInstanceCircuitView() == ((CSubcircuitInstanceView*)pcTop->FindComponent("B5"))->GetInstanceCircuitView());

	cFileUtil.MakeDir("Output");
	AssertTrue(SaveCircuitsFile(&cCircuits, pcTop, NULL, "Output" _FS_ "Audio Board.xml"));
	AssertKicadSchemLogicimExpected("Audio Board");
	cLoaded.Init();
	AssertTrue(LoadCircuitsFile(&cLoaded, "Audio Board", NULL, NULL, "Output" _FS_ "Audio Board.xml"));
	AssertSize(cCircuits.NumCircuits(), cLoaded.NumCircuits());
	AssertSize(pcTop->NumComponents(), cLoaded.Get("Audio Board")->NumComponents());
	AssertSize(pcTop->NumTraces(), cLoaded.Get("Audio Board")->NumTraces());
	cLoaded.Kill();

	//A board that isn't there is a placeholder (and an error).
	{
		SLogConfig	sLogConfig;

		sLogConfig = gcLogger.SetSilent();
		AssertNull(cImporter.Import("${_658_COMPUTER_}/Kicad/Computer/Nothing/Nothing.kicad_sch"));
		AssertNull(cImporter.Import("${_NOT_SET_}/Nothing.kicad_sch"));
		gcLogger.SetConfig(&sLogConfig);
	}

	cImporter.Kill();
	cCircuits.Kill();
	cVariables.Kill();

	ORoot()->Remove(pFonts);
	pFonts = NULL;
	ORoot()->RemoveAll();
	ObjectsFlush();
	ObjectsKill(false);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void AssertKicadSchemBoardFault(EKicadSchemBoardFault eExpected, const char* szExpected, CKicadSchemBoardImporter* pcImporter, size uiIndex)
{
	AssertTrue(uiIndex < pcImporter->NumFaults());
	if (uiIndex < pcImporter->NumFaults())
	{
		AssertInt(eExpected, pcImporter->GetFault(uiIndex));
		AssertString(szExpected, pcImporter->GetFaultText(uiIndex));
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The Audio Board drawn with symbols that have no Schematic property, as
// the real boards' schematics are: each board's schematic is its symbol's
// in the HCP65 library, which the library table finds, and the circuits
// are those made with the property in the schematic, byte for byte.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicimBoardsFromLibrary(void)
{
	Ptr<CCircuitFonts>			pFonts;
	CKicadPathVariables			cVariables;
	CKicadSymbolLibraries		cLibraries;
	CCircuitViews				cCircuits;
	CKicadSchemBoardImporter	cImporter;
	CCircuitView*				pcTop;
	CFileUtil					cFileUtil;
	CChars						szFaults;
	CChars						szExpected;

	ObjectsInit();
	pFonts = LoadCircuitFonts(KICAD_SCHEM_LOGICIM_FONTS, CCO_Unknown);
	ORoot()->Add(pFonts);
	InitKicadSchemTestVariables(&cVariables);
	cLibraries.Init(&cVariables);
	AssertTrue(cLibraries.LoadGlobalTable("Input" _FS_ "Kicad" _FS_ "sym-lib-table"));

	//Without the libraries every board on it is a placeholder.  (Cancelled, its circuit is built and not laid out.)
	cCircuits.Init();
	cImporter.Init(&cCircuits, &pFonts, &cVariables);
	cImporter.Cancel();
	AssertTrue(cImporter.Begin("${_658_COMPUTER_}/Kicad/Library/Audio Board/Audio Board.kicad_sch"));
	AssertNull(cImporter.End());
	AssertSize(1, cImporter.NumBoards());
	AssertSize(0, cImporter.GetBoard((size)0)->GetCounts()->uiBoards);
	AssertSize(15, cImporter.GetBoard((size)0)->GetCounts()->uiPlaceholders);

	//Each of its fifteen board symbols is kept as one that names no schematic, and its flash chip as one with no contents.
	AssertSize(16, cImporter.NumFaults());
	AssertSize(1, cImporter.NumFaults(KSBF_NoContents));
	AssertSize(15, cImporter.NumFaults(KSBF_NoSchematic));
	AssertInt(KSBF_NoSchematic, cImporter.GetFault(0));
	szFaults.Init();
	cImporter.GetFaultsText(&szFaults, 2);
	szExpected.Init("Board symbols that name no schematic, left as placeholders: 15\n    ");
	szExpected.Append(cImporter.GetFaultText(0));
	szExpected.Append("\n    ");
	szExpected.Append(cImporter.GetFaultText(1));
	szExpected.Append("\n    and 13 more\n");
	szExpected.Append("Memories and programmable logic with no contents' file, a flash's bytes all $FF: 1\n    IC2 (Microchip:SST39VF010-70-4I-NHE) on Audio Board: no Contents field\n");
	AssertString(szExpected.Text(), szFaults.Text());
	AssertTrue(szExpected.Contains(" (HCP65:"));
	AssertTrue(szExpected.Contains(") on Audio Board\n"));
	szExpected.Kill();
	szFaults.Kill();
	cImporter.Kill();
	cCircuits.Kill();

	//With them: the HCP65 library is read; the board's parts' libraries aren't in the table.
	cCircuits.Init();
	cImporter.Init(&cCircuits, &pFonts, &cVariables);
	cImporter.SetLibraries(&cLibraries);
	pcTop = cImporter.Import("${_658_COMPUTER_}/Kicad/Library/Audio Board/Audio Board.kicad_sch");
	AssertNotNull(pcTop);
	AssertString("Audio Board", pcTop->GetTypeName());
	AssertSize(13, cImporter.NumBoards());
	AssertSize(15, cImporter.GetBoardForCircuit(pcTop)->GetCounts()->uiBoards);
	AssertSize(0, cImporter.GetBoardForCircuit(pcTop)->GetCounts()->uiPlaceholders);
	AssertSize(1, cLibraries.NumLibrariesRead());
	AssertSize(1, cImporter.NumFaults());
	AssertKicadSchemBoardFault(KSBF_NoContents, "IC2 (Microchip:SST39VF010-70-4I-NHE) on Audio Board: no Contents field", &cImporter, 0);
	cFileUtil.MakeDir("Output");
	AssertTrue(SaveCircuitsFile(&cCircuits, pcTop, NULL, "Output" _FS_ "Audio Board Library.xml"));
	AssertFile("Input" _FS_ "Logicim" _FS_ "Audio Board.xml", "Output" _FS_ "Audio Board Library.xml");
	cImporter.Kill();
	cCircuits.Kill();
	cLibraries.Kill();

	//A schematic whose own copies of the symbols have the property doesn't ask the library for it.
	cLibraries.Init(&cVariables);
	AssertTrue(cLibraries.LoadGlobalTable("Input" _FS_ "Kicad" _FS_ "sym-lib-table"));
	cCircuits.Init();
	cImporter.Init(&cCircuits, &pFonts, &cVariables);
	cImporter.SetLibraries(&cLibraries);
	cImporter.Cancel();
	AssertTrue(cImporter.Begin("${_658_COMPUTER_}/Kicad/Computer/Audio/Audio Clock/Audio Clock.kicad_sch"));
	AssertNull(cImporter.End());
	AssertSize(1, cImporter.NumBoards());
	AssertSize(0, cImporter.GetBoard((size)0)->GetCounts()->uiBoards);
	cImporter.Kill();
	cCircuits.Kill();
	cLibraries.Kill();
	cVariables.Kill();

	ORoot()->Remove(pFonts);
	pFonts = NULL;
	ORoot()->RemoveAll();
	ObjectsFlush();
	ObjectsKill(false);
}


//////////////////////////////////////////////////////////////////////////
//
// What an import can't make whole is kept, with why.  Faults.kicad_sch
// draws the Power and Reset board's symbol nine times: one of each kind
// of fault, one that is whole (B7) and one as a chip (U1), which is a
// placeholder and no fault.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicimBoardFaults(void)
{
	Ptr<CCircuitFonts>			pFonts;
	CKicadPathVariables			cVariables;
	CKicadSymbolLibraries		cLibraries;
	CCircuitViews				cCircuits;
	CKicadSchemBoardImporter	cImporter;
	CCircuitView*				pcTop;
	CChars						szFaults;
	SLogConfig					sLogConfig;
	char						szNoTable[] = "(sym_lib_table (version 7) (lib (name \"Other\") (type \"KiCad\") (uri \"${_658_COMPUTER_}/Kicad/Symbols/HCP65.kicad_sym\") (options \"\") (descr \"\")))";

	ObjectsInit();
	pFonts = LoadCircuitFonts(KICAD_SCHEM_LOGICIM_FONTS, CCO_Unknown);
	ORoot()->Add(pFonts);
	InitKicadSchemTestVariables(&cVariables);

	//With no libraries.  The faults are in the order the symbols are drawn.
	cCircuits.Init();
	cImporter.Init(&cCircuits, &pFonts, &cVariables);
	AssertSize(0, cImporter.NumFaults());
	sLogConfig = gcLogger.SetSilent();  //Each is an error too.
	pcTop = cImporter.Import("${_658_COMPUTER_}/Kicad/Library/Faults/Faults.kicad_sch");
	gcLogger.SetConfig(&sLogConfig);
	AssertNotNull(pcTop);
	AssertSize(3, cImporter.GetBoardForCircuit(pcTop)->GetCounts()->uiBoards);
	AssertSize(6, cImporter.GetBoardForCircuit(pcTop)->GetCounts()->uiPlaceholders);
	AssertSize(7, cImporter.NumFaults());
	AssertKicadSchemBoardFault(KSBF_NoFile, "B1 (HCP65:Power_and_Reset) on Faults: ${_658_COMPUTER_}/Kicad/Library/Faults/Missing.kicad_sch", &cImporter, 0);
	AssertKicadSchemBoardFault(KSBF_NoFile, "B2 (HCP65:Power_and_Reset) on Faults: ${_NOT_SET_}/Board.kicad_sch", &cImporter, 1);
	AssertKicadSchemBoardFault(KSBF_OnItself, "B3 (HCP65:Power_and_Reset) on Faults: ${_658_COMPUTER_}/Kicad/Library/Faults/Faults.kicad_sch", &cImporter, 2);
	AssertKicadSchemBoardFault(KSBF_NoConnector, "B4 (HCP65:Power_and_Reset) on Faults: ${_658_COMPUTER_}/Passives.kicad_sch", &cImporter, 3);
	AssertKicadSchemBoardFault(KSBF_Pinout, "B5 (HCP65:Power_and_Reset) on Faults: [J2 1-20, J3 1-19], the symbol's 40 pins, the board's J2 20, J1 3, J3 20", &cImporter, 4);
	AssertKicadSchemBoardFault(KSBF_NotNumbered, "B6 (HCP65:Power_and_Reset) on Faults: the symbol's 40 pins, the board's J2 32", &cImporter, 5);
	AssertKicadSchemBoardFault(KSBF_NoSchematic, "B8 (HCP65:Power_and_Reset) on Faults", &cImporter, 6);
	AssertSize(2, cImporter.NumFaults(KSBF_NoFile));
	AssertSize(1, cImporter.NumFaults(KSBF_Pinout));
	AssertSize(0, cImporter.NumFaults(KSBF_NoLibrary));

	//All of them as text: each kind there is, how many, the first of them and how many more.
	szFaults.Init();
	cImporter.GetFaultsText(&szFaults, 1);
	AssertString("\
Board symbols that name no schematic, left as placeholders: 1\n\
    B8 (HCP65:Power_and_Reset) on Faults\n\
Boards whose schematic isn't there or couldn't be read, left as placeholders: 2\n\
    B1 (HCP65:Power_and_Reset) on Faults: ${_658_COMPUTER_}/Kicad/Library/Faults/Missing.kicad_sch\n\
    and 1 more\n\
Boards drawn on themselves, left as placeholders: 1\n\
    B3 (HCP65:Power_and_Reset) on Faults: ${_658_COMPUTER_}/Kicad/Library/Faults/Faults.kicad_sch\n\
Boards with no connector, left as placeholders: 1\n\
    B4 (HCP65:Power_and_Reset) on Faults: ${_658_COMPUTER_}/Passives.kicad_sch\n\
Boards whose connectors don't fit their symbol's pins, drawn with no pin joined: 1\n\
    B6 (HCP65:Power_and_Reset) on Faults: the symbol's 40 pins, the board's J2 32\n\
Boards whose Pinout field doesn't fit their connectors, drawn with no pin joined: 1\n\
    B5 (HCP65:Power_and_Reset) on Faults: [J2 1-20, J3 1-19], the symbol's 40 pins, the board's J2 20, J1 3, J3 20\n", szFaults.Text());
	szFaults.Kill();
	cImporter.Kill();
	cCircuits.Kill();

	//With libraries: B8's library, HCP65, is in the table but hasn't the symbol.  Cancelled, the faults are kept all
	//the same: they come of building the circuits.
	cLibraries.Init(&cVariables);
	AssertTrue(cLibraries.LoadGlobalTable("Input" _FS_ "Kicad" _FS_ "sym-lib-table"));
	cCircuits.Init();
	cImporter.Init(&cCircuits, &pFonts, &cVariables);
	cImporter.SetLibraries(&cLibraries);
	cImporter.Cancel();
	sLogConfig = gcLogger.SetSilent();
	AssertTrue(cImporter.Begin("${_658_COMPUTER_}/Kicad/Library/Faults/Faults.kicad_sch"));
	AssertNull(cImporter.End());
	gcLogger.SetConfig(&sLogConfig);
	AssertSize(7, cImporter.NumFaults());
	AssertKicadSchemBoardFault(KSBF_NoFile, "B1 (HCP65:Power_and_Reset) on Faults: ${_658_COMPUTER_}/Kicad/Library/Faults/Missing.kicad_sch", &cImporter, 0);
	AssertKicadSchemBoardFault(KSBF_NoLibrary, "B8 (HCP65:Power_and_Reset) on Faults: its library hasn't the symbol", &cImporter, 6);
	AssertSize(0, cImporter.NumFaults(KSBF_NoSchematic));
	cImporter.Kill();
	cCircuits.Kill();
	cLibraries.Kill();

	//And where no table has its library.
	cLibraries.Init(&cVariables);
	AssertTrue(cLibraries.ReadTable(szNoTable, "Table"));
	cCircuits.Init();
	cImporter.Init(&cCircuits, &pFonts, &cVariables);
	cImporter.SetLibraries(&cLibraries);
	cImporter.Cancel();
	sLogConfig = gcLogger.SetSilent();
	AssertTrue(cImporter.Begin("${_658_COMPUTER_}/Kicad/Library/Faults/Faults.kicad_sch"));
	AssertNull(cImporter.End());
	gcLogger.SetConfig(&sLogConfig);
	AssertSize(7, cImporter.NumFaults());
	AssertKicadSchemBoardFault(KSBF_NoLibrary, "B8 (HCP65:Power_and_Reset) on Faults: its library isn't in a symbol library table", &cImporter, 6);
	szFaults.Init();
	cImporter.GetFaultsText(&szFaults, 0);
	AssertTrue(szFaults.StartsWith("Board symbols whose library wasn't found, left as placeholders: 1\n    and 1 more\nBoards whose schematic"));
	szFaults.Kill();
	cImporter.Kill();
	cCircuits.Kill();
	cLibraries.Kill();
	cVariables.Kill();

	ORoot()->Remove(pFonts);
	pFonts = NULL;
	ORoot()->RemoveAll();
	ObjectsFlush();
	ObjectsKill(false);
}


//////////////////////////////////////////////////////////////////////////
//
// A chip of a family with no timings is imported with LVC's, and is a
// fault: one for its two gates.  Families.kicad_sch has an AC chip, an HC
// one, whose timings there are, and one with no family.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicimFamilyFaults(void)
{
	Ptr<CCircuitFonts>			pFonts;
	CKicadPathVariables			cVariables;
	CCircuitViews				cCircuits;
	CKicadSchemBoardImporter	cImporter;
	CCircuitView*				pcTop;
	CIntegratedCircuitView*		pcGate;
	size						i;

	ObjectsInit();
	pFonts = LoadCircuitFonts(KICAD_SCHEM_LOGICIM_FONTS, CCO_Unknown);
	ORoot()->Add(pFonts);
	InitKicadSchemTestVariables(&cVariables);

	cCircuits.Init();
	cImporter.Init(&cCircuits, &pFonts, &cVariables);
	pcTop = cImporter.Import("${_658_COMPUTER_}/Kicad/Library/Families/Families.kicad_sch");
	AssertNotNull(pcTop);
	AssertSize(0, cImporter.GetBoardForCircuit(pcTop)->GetCounts()->uiPlaceholders);
	AssertSize(5, pcTop->NumComponents());
	for (i = 0; i < pcTop->NumComponents(); i++)
	{
		pcGate = (CIntegratedCircuitView*)pcTop->GetComponent(i);
		AssertString((strncmp(pcGate->GetName(), "U2", 2) == 0) ? "HC" : "LVC", pcGate->GetFamily());
	}
	AssertSize(2, cImporter.NumFaults());
	AssertKicadSchemBoardFault(KSBF_NoTimings, "U1 (Test:74AC02) on Families: AC", &cImporter, 0);
	AssertKicadSchemBoardFault(KSBF_NoTimings, "U3 (Test:7408) on Families: no family in its name", &cImporter, 1);
	cImporter.Kill();
	cCircuits.Kill();
	cVariables.Kill();

	ORoot()->Remove(pFonts);
	pFonts = NULL;
	ORoot()->RemoveAll();
	ObjectsFlush();
	ObjectsKill(false);
}


//////////////////////////////////////////////////////////////////////////
//
// A memory's Contents field names its file, from the schematic's folder.  A
// flash without the field, and any memory whose file isn't there, is a
// fault; an SRAM without it isn't.  A symbol's data, below it, is on the
// right, and its address where the sheet has it.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicimMemories(void)
{
	Ptr<CCircuitFonts>			pFonts;
	CKicadPathVariables			cVariables;
	CCircuitViews				cCircuits;
	CKicadSchemBoardImporter	cImporter;
	CCircuitView*				pcTop;
	CMemoryView*				pcMemory;
	CFileUtil					cFileUtil;
	SLogConfig					sLogConfig;

	ObjectsInit();
	pFonts = LoadCircuitFonts(KICAD_SCHEM_LOGICIM_FONTS, CCO_Unknown);
	ORoot()->Add(pFonts);
	InitKicadSchemTestVariables(&cVariables);

	cCircuits.Init();
	cImporter.Init(&cCircuits, &pFonts, &cVariables);
	sLogConfig = gcLogger.SetSilent();
	pcTop = cImporter.Import("${_658_COMPUTER_}/Kicad/Library/Memories/Memories.kicad_sch");
	gcLogger.SetConfig(&sLogConfig);
	AssertNotNull(pcTop);
	AssertSize(0, cImporter.GetBoardForCircuit(pcTop)->GetCounts()->uiPlaceholders);
	AssertSize(5, pcTop->NumComponents());

	pcMemory = (CMemoryView*)pcTop->FindComponent("IC1");
	AssertNotNull(pcMemory);
	AssertString("SST39VF010-70-4I-NHE", pcMemory->GetPartNumber());
	AssertTrue(cFileUtil.IsAbsolutePath(pcMemory->GetContents()));
	AssertTrue(cFileUtil.Exists(pcMemory->GetContents()));
	AssertInt(ROT_East, pcMemory->GetRotation());
	AssertTrue(pcMemory->GetPortView("A16")->GetGridPosition().x < pcMemory->GetPosition().x);
	AssertTrue(pcMemory->GetPortView("A16")->GetGridPosition().y < pcMemory->GetPortView("A0")->GetGridPosition().y);
	AssertTrue(pcMemory->GetPortView("D0")->GetGridPosition().x > pcMemory->GetPosition().x);
	AssertTrue(pcMemory->GetPortView("D7")->GetGridPosition().y < pcMemory->GetPortView("D0")->GetGridPosition().y);

	AssertString("", ((CMemoryView*)pcTop->FindComponent("IC2"))->GetContents());
	AssertFalse(cFileUtil.Exists(((CMemoryView*)pcTop->FindComponent("IC3"))->GetContents()));
	AssertString("IS61C256AL-12", ((CMemoryView*)pcTop->FindComponent("IC4"))->GetPart()->szPartNumber);
	AssertString("", ((CMemoryView*)pcTop->FindComponent("IC5"))->GetContents());

	AssertSize(3, cImporter.NumFaults());
	AssertKicadSchemBoardFault(KSBF_NoContents, "IC2 (Test:SST39VF010-70-4I-NHE) on Memories: no Contents field", &cImporter, 0);
	AssertKicadSchemBoardFault(KSBF_NoContents, "IC3 (Test:SST39VF010-70-4I-NHE) on Memories: Nothing.bin", &cImporter, 1);
	AssertKicadSchemBoardFault(KSBF_NoContents, "IC5 (Test:SST39VF010-70-4I-NHE) on Memories: ${_NOT_SET_}/Flash.bin", &cImporter, 2);
	cImporter.Kill();
	cCircuits.Kill();
	cVariables.Kill();

	ORoot()->Remove(pFonts);
	pFonts = NULL;
	ORoot()->RemoveAll();
	ObjectsFlush();
	ObjectsKill(false);
}


//An importer, with the test's fonts and path variables, and the circuits it makes.
struct SKicadSchemTestImport
{
	Ptr<CCircuitFonts>			pFonts;
	CKicadPathVariables			cVariables;
	CCircuitViews				cCircuits;
	CKicadSchemBoardImporter	cImporter;

	void	Init(void);
	void	Kill(void);
	void	AssertWhole(CCircuitView* pcTop);
};


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemTestImport::Init(void)
{
	ObjectsInit();
	pFonts = LoadCircuitFonts(KICAD_SCHEM_LOGICIM_FONTS, CCO_Unknown);
	ORoot()->Add(pFonts);
	InitKicadSchemTestVariables(&cVariables);
	cCircuits.Init();
	cImporter.Init(&cCircuits, &pFonts, &cVariables);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemTestImport::Kill(void)
{
	cImporter.Kill();
	cCircuits.Kill();
	cVariables.Kill();
	ORoot()->Remove(pFonts);
	pFonts = NULL;
	ORoot()->RemoveAll();
	ObjectsFlush();
	ObjectsKill(false);
}


//////////////////////////////////////////////////////////////////////////
//
// The board imported with a model for every chip, every wire drawn and no
// faults.
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemTestImport::AssertWhole(CCircuitView* pcTop)
{
	AssertNotNull(pcTop);
	AssertSize(0, cImporter.GetBoardForCircuit(pcTop)->GetCounts()->uiPlaceholders);
	AssertSize(0, cImporter.GetBoardForCircuit(pcTop)->GetCounts()->uiUnconnected);
	AssertSize(0, cImporter.NumFaults());
}


//////////////////////////////////////////////////////////////////////////
//
// A W65C816S is the processor, its data, below the symbol, on its left under
// BE and its address a bus.  An LTC6903 is its chip, and an oscillator a
// clock at its part number's frequency, with an enable if its symbol has one.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicimChips(void)
{
	SKicadSchemTestImport		sImport;
	CCircuitView*				pcTop;
	CW65C816View*				pcMPU;
	CClockView*					pcClock;

	sImport.Init();
	pcTop = sImport.cImporter.Import("${_658_COMPUTER_}/Kicad/Library/Chips/Chips.kicad_sch");
	sImport.AssertWhole(pcTop);

	pcMPU = (CW65C816View*)pcTop->FindComponent("IC1");
	AssertNotNull(pcMPU);
	AssertString("W65C816", pcMPU->GetXMLName());
	AssertFalse(pcMPU->HasSinglePins());
	AssertSize(8, pcMPU->GetPortView("Data 0")->NumPortNames());
	AssertInt(pcMPU->GetPortView("BE")->GetGridPosition().x, pcMPU->GetPortView("Data 0")->GetGridPosition().x);
	AssertTrue(pcMPU->GetPortView("Data 0")->GetGridPosition().y > pcMPU->GetPortView("BE")->GetGridPosition().y);
	AssertTrue(pcMPU->GetPortView("Address 0")->GetGridPosition().x > pcMPU->GetPosition().x);
	AssertTrue(pcMPU->GetPortView("Address 0")->GetGridPosition().y < pcMPU->GetPortView("MLB")->GetGridPosition().y);

	AssertString("LTC6903", pcTop->FindComponent("IC2")->GetXMLName());
	AssertSize(6, pcTop->FindComponent("IC2")->NumPortViews());
	pcClock = (CClockView*)pcTop->FindComponent("Y1");
	AssertString("Clock", pcClock->GetXMLName());
	AssertDouble(1843200, pcClock->GetFrequency(), 3);
	AssertTrue(pcClock->HasEnable());
	pcClock = (CClockView*)pcTop->FindComponent("Y2");
	AssertDouble(25175000, pcClock->GetFrequency(), 3);
	AssertFalse(pcClock->HasEnable());
	sImport.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A real time clock, a UART, a transceiver, a VIA, an SDRAM, programmable logic
// and an SD card's socket are their chips with their buses, and the pins their
// models haven't got are left out.  The logic's contents are its Contents
// field's.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicimPeripherals(void)
{
	SKicadSchemTestImport	sImport;
	CCircuitView*			pcTop;
	CFileUtil				cFileUtil;
	const char*				aszNames[] = { "RealTimeClock", "LineTransceiver", "ProgrammableLogic", "W65C22", "TL16C550", "SynchronousDRAM", "SDCard" };
	size					auiSizes[] = { 9, 8, 18, 14, 29, 10, 6 };
	const char*				aszReferences[] = { "IC1", "IC2", "IC3", "IC4", "IC5", "IC6", "J7" };
	size					i;
	const char*				szParts;

	NumberInit();
	szParts = "J1 Edge; pas P 1 D0; pas P 2 D1; pas P 3 D2; pas P 4 D3; pas P 5 D4; pas P 6 D5; pas P 7 D6; pas P 8 D7; pas P 9 GND; pas P 10 3.3V; pas P 11 5V; pas P 12 S; pas P 13 T\n"
		"IC1 BQ4802LYPWR; pas VOUT 1 -; pas X1 2 -; pas X2 3 -; pas ~{WDO} 4 -; pas ~{INT} 5 S; pas ~{RST} 6 -; pas A3 7 T; pas A2 8 T; pas A1 9 T; pas A0 10 T; "
		"pas DQ0 11 D0; pas DQ1 12 D1; pas DQ2 13 D2; pas GND 14 GND; pas DQ3 15 D3; pas DQ4 16 D4; pas DQ5 17 D5; pas DQ6 18 D6; pas DQ7 19 D7; pas GND 20 GND; "
		"pas ~{CS} 21 T; pas ~{OE} 22 T; pas WDI 23 -; pas BC 24 -; pas ~{CE}_{OUT} 25 -; pas ~{CE}_{IN} 26 T; pas ~{WE} 27 T; pas 3V 28 3.3V\n"
		"IC2 MAX232ECDR; pas C1+ 1 -; out VS+ 2 -; pas C1- 3 -; pas C2+ 4 -; pas C2- 5 -; out VS- 6 -; out TOUT2 7 -; in RIN2 8 T; out ROUT2 9 -; in TIN2 10 T; "
		"in TIN1 11 T; out ROUT1 12 -; in RIN1 13 T; out TOUT1 14 TX; pas GND 15 GND; pas 5V 16 5V\n"
		"C3 G17C0900132EU; pas 3 3 TX\nC4 100nF; pas ~ 1 CX; pas ~ 2 GND\n"
		"IC3 ATF16V8BQL-15XU Contents=../Input/HEX7SEG.jed; in CLK/IN 1 T; in IN1 2 T; in IN2 3 T; in IN3/PD 4 T; in IN4 5 T; in IN5 6 T; in IN6 7 T; in IN7 8 T; in IN8 9 T; pas GND 10 GND; "
		"in IN9/~{OE} 11 T; tri I/O0 12 -; tri I/O1 13 -; tri I/O2 14 -; tri I/O3 15 -; tri I/O4 16 -; tri I/O5 17 -; tri I/O6 18 -; tri I/O7 19 -; pas 5V 20 5V\n"
		"IC4 W65C22S6TQG-14; tri PA5 1 -; tri PA6 2 -; tri PA7 3 -; tri PB0 4 -; tri PB1 6 -; tri PB2 7 -; tri PB3 8 -; tri PB4 9 -; tri PB5 10 -; tri PB6 11 -; tri PB7 12 -; tri CB1 13 -; "
		"tri CB2 14 -; pas 5V 15 5V; out ~{IRQ} 17 -; in R~{W} 18 T; in ~{CS2} 19 T; in CS1 20 T; in PHI2 21 T; tri D7 22 D7; tri D6 23 D6; tri D5 24 D5; tri D4 25 D4; tri D3 26 D3; "
		"tri D2 28 D2; tri D1 29 D1; tri D0 30 D0; in ~{RES} 31 T; in RS3 33 T; in RS2 34 T; in RS1 35 T; in RS0 36 T; tri CA2 37 -; tri CA1 38 -; pas GND 39 GND; "
		"tri PA0 40 -; tri PA1 41 -; tri PA2 42 -; tri PA3 43 -; tri PA4 44 -\n"
		"IC5 TL16C550DPTR; tri D5 2 D5; tri D6 3 D6; tri D7 4 D7; in RCLK 5 T; in SIN 7 T; out SOUT 8 -; in CS0 9 T; in CS1 10 T; in ~{CS2} 11 T; out ~{BAUDOUT} 12 -; in XIN 14 T; out XOUT 15 -; "
		"in ~{WR1} 16 T; in WR2 17 T; pas GND 18 GND; in ~{RD1} 19 T; in RD2 20 T; out DDIS 22 -; out ~{TXRDY} 23 -; in ~{ADS} 24 T; in A2 26 T; in A1 27 T; in A0 28 T; out ~{RXRDY} 29 -; "
		"out INTRPT 30 -; out ~{OUT2} 31 -; out ~{RTS} 32 -; out ~{DTR} 33 -; out ~{OUT1} 34 -; in MR 35 T; in ~{CTS} 38 T; in ~{DSR} 39 T; in ~{DCD} 40 T; in ~{RI} 41 T; pas 5V 42 5V; "
		"tri D0 43 D0; tri D1 44 D1; tri D2 45 D2; tri D3 46 D3; tri D4 47 D4\n"
		"IC6 AS4C32M8SA-6TIN; pas 3V 1 3.3V; tri D0 2 D0; pas VDDQ 3 3.3V; tri D1 5 D1; pas VSSQ 6 GND; tri D2 8 D2; tri D3 11 D3; in ~{WE} 16 T; in ~{CAS} 17 T; in ~{RAS} 18 T; in ~{CS} 19 T; "
		"in BA0 20 T; in BA1 21 T; in A10 22 T; in A0 23 T; in A1 24 T; in A2 25 T; in A3 26 T; pas GND 28 GND; in A4 29 T; in A5 30 T; in A6 31 T; in A7 32 T; in A8 33 T; in A9 34 T; "
		"in A11 35 T; in A12 36 T; in CKE 37 T; in CLK 38 T; in DQM 39 T; tri D4 44 D4; tri D5 47 D5; tri D6 50 D6; tri D7 53 D7\n"
		"J7 SDK-9BNS-K13-GS-TB_LF__SN_1; bi DAT2 1 D2; bi CD/DAT3 2 D3; in CMD 3 T; pas SHELL_GND_1 G2 GND; pas CARD_DETECT_SW CD1 S; pas VSS 4 GND; pas VDD 5 3.3V; in CLK 6 T; pas VSS 7 GND; "
		"bi DAT0 8 D0; bi DAT1 9 D1; pas WRITE_PROTECT_SW WP1 -; pas TERMINAL_GND G1 GND\n";
	cFileUtil.MakeDir("Output");
	WriteTestSchematic("Output" _FS_ "Peripherals.kicad_sch", szParts);
	sImport.Init();
	pcTop = sImport.cImporter.Import("Output" _FS_ "Peripherals.kicad_sch");
	sImport.AssertWhole(pcTop);
	for (i = 0; i < 7; i++)
	{
		//A card's socket is a chip, though it's a J as a connector is.
		AssertNotNull(pcTop->FindComponent(aszReferences[i]));
		AssertString(aszNames[i], pcTop->FindComponent(aszReferences[i])->GetXMLName());
		AssertTrue(pcTop->FindComponent(aszReferences[i])->NumPortViews() >= auiSizes[i]);
	}
	AssertNotNull(strstr(((CProgrammableLogicView*)pcTop->FindComponent("IC3"))->GetContents(), "HEX7SEG.jed"));
	//A D-subminiature socket is a connector, though it's a C as a capacitor is.
	AssertNotNull(pcTop->FindComponent("TX"));
	AssertNull(pcTop->FindComponent("CX"));
	sImport.Kill();
	NumberKill();
}


//////////////////////////////////////////////////////////////////////////
//
// A chip knows its symbol's pins, and that an output leaves through a resistor
// large enough for it to lose to another on the resistor's other side.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicimSeriesResistors(void)
{
	SKicadSchemTestImport	sImport;
	CCircuitView*			pcTop;
	CXMLWriter				cWriter;
	CFileUtil				cFileUtil;
	CChars					szText;
	const char*				szBuffers;

	NumberInit();
	szBuffers = "J1 Edge; pas P 1 A; pas P 2 OUT1; pas P 3 OUT2; pas P 4 GND; pas P 5 3.3V; pas P 6 OE\n"
		"IC1 74LVC1G34; in A 2 A; out Y 4 Y1; pas GND 3 GND; pas 3V 5 3.3V\nIC2 74LVC1G34; in A 2 A; out Y 4 Y2; pas GND 3 GND; pas 3V 5 3.3V\n"
		"IC3 74LVC1G125; in A 2 A; in OE 1 OE; tri Y 4 OUT1; pas GND 3 GND; pas 3V 5 3.3V\n"
		"R1 220; pas ~ 1 Y1; pas ~ 2 OUT1\nR2 22; pas ~ 1 Y2; pas ~ 2 OUT2\n";
	cFileUtil.MakeDir("Output");
	WriteTestSchematic("Output" _FS_ "Resistors.kicad_sch", szBuffers);
	sImport.Init();
	pcTop = sImport.cImporter.Import("Output" _FS_ "Resistors.kicad_sch");
	AssertNotNull(pcTop);
	szText.Init();
	AssertTrue(pcTop->FindComponent("IC1")->GetSchematicPin("Output", &szText));
	AssertString("4", szText.Text());
	szText.Clear();
	AssertTrue(pcTop->FindComponent("IC1")->GetSchematicPort("2", &szText));
	AssertString("Input", szText.Text());
	AssertFalse(pcTop->FindComponent("IC1")->GetSchematicPort("22", &szText));
	AssertFalse(pcTop->FindComponent("IC1")->GetSchematicPin("Out", &szText));
	szText.Kill();
	cWriter.Init();
	pcTop->FindComponent("IC1")->SaveXML(&cWriter);
	AssertNotNull(strstr(cWriter.GetText(), "seriesResistors=\"Output=220\""));
	cWriter.Kill();
	cWriter.Init();
	pcTop->FindComponent("IC2")->SaveXML(&cWriter);
	AssertNull(strstr(cWriter.GetText(), "seriesResistors"));
	cWriter.Kill();
	sImport.Kill();
	NumberKill();
}


//////////////////////////////////////////////////////////////////////////
//
// The bus switches as the boards draw them: each its own part and family,
// on its supply's rail, an LSF0204's B side on its REFB's.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicimSwitches(void)
{
	SKicadSchemTestImport	sImport;
	CCircuitView*			pcTop;
	CLogic74PackageView*	pcSwitch;
	CChars					szPartNumber;
	const char*				aszReferences[] = { "IC1", "IC2", "IC3", "IC4" };
	const char*				aszPartNumbers[] = { "PI3B3251", "74CBT3244", "74CBT3257", "LSF0204" };
	const char*				aszRails[] = { "3.3V", "5V", "5V", "3.3V" };
	size					auiPorts[] = { 13, 18, 14, 9 };
	size					i;

	sImport.Init();
	pcTop = sImport.cImporter.Import("${_658_COMPUTER_}/Kicad/Library/Switches/Switches.kicad_sch");
	sImport.AssertWhole(pcTop);
	for (i = 0; i < 4; i++)
	{
		pcSwitch = (CLogic74PackageView*)pcTop->FindComponent(aszReferences[i]);
		AssertNotNull(pcSwitch);
		AssertString("Logic74Package", pcSwitch->GetXMLName());
		szPartNumber.Init();
		pcSwitch->GetPartNumber(&szPartNumber);
		AssertString(aszPartNumbers[i], szPartNumber.Text());
		szPartNumber.Kill();
		AssertString(aszRails[i], pcSwitch->GetVccRail());
		AssertSize(auiPorts[i], pcSwitch->NumPortViews());
	}
	pcSwitch = (CLogic74PackageView*)pcTop->FindComponent("IC4");
	AssertString("5V", pcSwitch->GetSecondVccRail());
	AssertString("EN", pcSwitch->GetPortView("OE")->GetText());
	AssertFalse(pcSwitch->GetPortView("OE")->IsInverting());
	pcSwitch = (CLogic74PackageView*)pcTop->FindComponent("IC3");
	AssertString("1B2", pcSwitch->GetPortView("1I1")->GetText());
	sImport.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The counters, shift register and FIFO as the boards draw them, the
// FIFO's EN(TSC) its output enable.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicimCounters(void)
{
	SKicadSchemTestImport	sImport;
	CCircuitView*			pcTop;
	CLogic74PackageView*	pcCounter;
	CChars					szPartNumber;
	const char*				aszReferences[] = { "IC1", "IC2", "IC3", "IC4", "IC5" };
	const char*				aszPartNumbers[] = { "74HCT193", "74HCT4040", "74HC590", "74LVC595", "74HCT40105" };
	const char*				aszRails[] = { "5V", "5V", "5V", "3.3V", "5V" };
	size					i;

	sImport.Init();
	pcTop = sImport.cImporter.Import("${_658_COMPUTER_}/Kicad/Library/Counters/Counters.kicad_sch");
	sImport.AssertWhole(pcTop);
	for (i = 0; i < 5; i++)
	{
		pcCounter = (CLogic74PackageView*)pcTop->FindComponent(aszReferences[i]);
		AssertNotNull(pcCounter);
		AssertString("Logic74Package", pcCounter->GetXMLName());
		szPartNumber.Init();
		pcCounter->GetPartNumber(&szPartNumber);
		AssertString(aszPartNumbers[i], szPartNumber.Text());
		szPartNumber.Kill();
		AssertString(aszRails[i], pcCounter->GetVccRail());
	}
	AssertSize(14, pcTop->FindComponent("IC2")->NumPortViews());
	sImport.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit made from a sheet's file: its board, named szCircuit, has
// the inverter and the flash's sheet, with the references and the
// flash's file of its own sheet.
//
//////////////////////////////////////////////////////////////////////////
static void AssertKicadSchemTestSheet(SKicadSchemTestImport* psImport, const char* szSheet, const char* szMemory, const char* szInverter, const char* szFlash, const char* szContents)
{
	CCircuitView*				pcCircuit;
	CSubcircuitInstanceView*	pcMemory;
	CMemoryView*				pcFlash;
	CKicadSchemBoard*			pcBoard;

	pcCircuit = psImport->cCircuits.Get(szSheet);
	AssertNotNull(pcCircuit);
	pcBoard = psImport->cImporter.GetBoardForCircuit(pcCircuit);
	AssertNotNull(pcBoard);
	AssertTrue(pcBoard->IsSheet());
	AssertSize(1, pcBoard->GetCounts()->uiSheets);
	AssertSize(2, pcBoard->GetCounts()->uiBoardPins);
	AssertNotNull(pcCircuit->FindComponent("A"));
	AssertNotNull(pcCircuit->FindComponent("Y"));
	AssertNotNull(pcCircuit->FindComponent(szInverter));

	pcMemory = (CSubcircuitInstanceView*)pcCircuit->FindComponent("Memory");
	AssertNotNull(pcMemory);
	AssertString(szMemory, pcMemory->GetTypeName());
	pcFlash = (CMemoryView*)pcMemory->GetInstanceCircuitView()->FindComponent(szFlash);
	AssertNotNull(pcFlash);
	AssertTrue(strstr(pcFlash->GetContents(), szContents) != NULL);
}


//////////////////////////////////////////////////////////////////////////
//
// The voltage on the circuit's pin's trace.
//
//////////////////////////////////////////////////////////////////////////
static float32 GetKicadSchemTestPinVoltage(CCircuitView* pcCircuit, const char* szPin, CViewPath* pcPath, CCircuitSimulation* pcSimulation)
{
	CPin*	pcPin;

	pcPin = (CPin*)pcCircuit->FindComponent(szPin)->GetComponent(pcPath, pcSimulation);
	AssertNotNull(pcPin);
	return pcPin->GetTracePort(0)->GetTrace()->GetVoltage(pcSimulation->GetTime());
}


//////////////////////////////////////////////////////////////////////////
//
// One schematic drawn as two sheets, First and Second, is two circuits,
// each with its own references, and with the flash's file, named by a field
// of its sheet, used two sheets down.  Their pins are where the sheets'
// are and join what's drawn to them: GND into First comes out high (Mid)
// and that, into Second, comes out low.  A sheet with no file, one that's
// the schematic it's drawn in, and a pin with no label in the sheet are
// faults.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicimSheets(void)
{
	SKicadSchemTestImport				sImport;
	CCircuitView*						pcTop;
	CSubcircuitInstanceView*			pcFirst;
	CSubcircuitInstanceView*			pcSecond;
	CPortView*							pcA;
	CPortView*							pcY;
	SLogConfig							sLogConfig;
	CFamilyVoltageConfigurationStore	cFamilies;
	CViewPaths							cPaths;
	CViewPath*							pcPath;
	Ptr<CCircuitSimulation>				pSimulation;

	sImport.Init();
	sLogConfig = gcLogger.SetSilent();
	pcTop = sImport.cImporter.Import("${_658_COMPUTER_}/Kicad/Library/Sheets/Sheets.kicad_sch");
	gcLogger.SetConfig(&sLogConfig);
	AssertNotNull(pcTop);
	AssertSize(5, sImport.cImporter.NumBoards());
	AssertFalse(sImport.cImporter.GetBoardForCircuit(pcTop)->IsSheet());
	AssertSize(2, sImport.cImporter.GetBoardForCircuit(pcTop)->GetCounts()->uiSheets);
	AssertSize(0, sImport.cImporter.GetBoardForCircuit(pcTop)->GetCounts()->uiUnconnected);
	AssertKicadSchemTestSheet(&sImport, "First", "Memory", "IC11", "IC12", "Sheets.kicad_sch");
	AssertKicadSchemTestSheet(&sImport, "Second", "Memory 2", "IC21", "IC22", "Inverter.kicad_sch");

	pcFirst = (CSubcircuitInstanceView*)pcTop->FindComponent("First");
	pcSecond = (CSubcircuitInstanceView*)pcTop->FindComponent("Second");
	AssertNotNull(pcFirst);
	AssertNotNull(pcSecond);
	AssertSize(2, pcFirst->NumPins());
	pcA = pcFirst->GetPin("A")->pcPortView;
	pcY = pcFirst->GetPin("Y")->pcPortView;
	AssertInt(pcA->GetGridPosition().y, pcY->GetGridPosition().y);
	AssertTrue(pcA->GetGridPosition().x < pcY->GetGridPosition().x);
	AssertInt(pcY->GetGridPosition().y, pcSecond->GetPin("A")->pcPortView->GetGridPosition().y);

	AssertSize(3, sImport.cImporter.NumFaults());
	AssertKicadSchemBoardFault(KSBF_NoSheet, "Loop (Sheets.kicad_sch) on Inverter", &sImport.cImporter, 0);
	AssertKicadSchemBoardFault(KSBF_SheetPin, "Second (Inverter.kicad_sch) on Sheets: Nothing", &sImport.cImporter, 1);
	AssertKicadSchemBoardFault(KSBF_NoSheet, "Missing (Nothing.kicad_sch) on Sheets", &sImport.cImporter, 2);

	cFamilies.Init();
	AssertTrue(cFamilies.Load(KICAD_SCHEM_TEST_BOARD_FAMILIES));
	cPaths.Init();
	pcPath = cPaths.AddTop(pcTop);
	pSimulation = OTMallocHeldByRoot<CCircuitSimulation>("Sheets");
	AssertTrue(pcTop->CreateSimulation(pcPath, &pSimulation, &cFamilies));
	pSimulation->RunToTime(NanosecondsToTime((int64)2000000));
	//LVC's outputs, at next to no load, are 0.2V from its supplies.
	AssertFloat(3.1f, GetKicadSchemTestPinVoltage(pcTop, "Mid", pcPath, &pSimulation), 2);
	AssertFloat(0.2f, GetKicadSchemTestPinVoltage(pcTop, "Out", pcPath, &pSimulation), 2);
	ORoot()->Remove(pSimulation);
	pSimulation = NULL;
	cPaths.Kill();
	cFamilies.Kill();
	sImport.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A connector of a board made by hand: uiNumPins pins numbered from 1,
// in a column at fX, pin 1 at fY and each next one fStep further down
// the sheet (up it, for a negative step).  Each pin's circuit pin is a
// pointer that stands for it and is never followed: uiBase and its
// number.
//
//////////////////////////////////////////////////////////////////////////
static CKicadSchemBoardConnector* AddKicadSchemTestConnector(CKicadSchemBoard* pcBoard, const char* szReference, size uiNumPins, float64 fX, float64 fY, float64 fStep, size uiBase)
{
	CKicadSchemBoardConnector*	pcConnector;
	size						i;
	CChars						szNumber;
	SFloat64Vec2				sPlace;

	pcConnector = pcBoard->AddConnector(szReference, uiNumPins);
	for (i = 1; i <= uiNumPins; i++)
	{
		szNumber.Init();
		szNumber.Append(i);
		sPlace.Init(fX, fY + fStep * (float64)(i - 1));
		pcConnector->AddPlace(szNumber.Text(), &sPlace);
		pcConnector->AddPin(szNumber.Text(), (CPinView*)(uiBase + i));
		szNumber.Kill();
	}
	return pcConnector;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void AssertKicadSchemBoardPinout(const char* szExpected, EKicadSchemBoardNumbering eExpected, CKicadSchemBoard* pcBoard, size uiNumSymbolPins, const char* szField = NULL)
{
	CChars	szPinout;

	AssertBool(eExpected != KSBN_None, pcBoard->NumberPins(uiNumSymbolPins, szField));
	AssertInt(eExpected, pcBoard->GetNumbering());
	szPinout.Init();
	pcBoard->GetPinout(&szPinout);
	AssertString(szExpected, szPinout.Text());
	szPinout.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A board's connectors' pins numbered as the pins of the symbol it's
// drawn as: one connector with as many pins is the symbol; failing that,
// the connectors whose pins add up, as a DIP's by where they're drawn.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemBoardNumbering(void)
{
	CKicadSchemBoard	cBoard;

	//One connector with as many pins as the symbol: its pins have the symbol's numbers, whatever else the board has.
	cBoard.Init("One.kicad_sch");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 8);
	AssertNull(cBoard.GetSymbolPin("1"));
	AddKicadSchemTestConnector(&cBoard, "J1", 3, 10, 10, 2.54, 0x1000);
	AddKicadSchemTestConnector(&cBoard, "J2", 8, 50, 10, 2.54, 0x2000);
	AddKicadSchemTestConnector(&cBoard, "J3", 5, 90, 10, 2.54, 0x3000);
	AssertKicadSchemBoardPinout("J2", KSBN_Connector, &cBoard, 8);
	AssertPointer((CPinView*)0x2001, cBoard.GetSymbolPin("1"));
	AssertPointer((CPinView*)0x2008, cBoard.GetSymbolPin("8"));
	AssertNull(cBoard.GetSymbolPin("9"));
	AssertNull(cBoard.GetSymbolPin(""));
	AssertNull(cBoard.GetSymbolPin(NULL));
	AssertNotNull(cBoard.FindConnector(8));
	AssertNull(cBoard.FindConnector(7));

	//Numbered again for a symbol with another number of pins: the two that add up to it, as a DIP's.  J1 and J3 add
	//up to 8, but a symbol with 8 pins is J2.
	AssertKicadSchemBoardPinout("J1 1-3, J2 8-1", KSBN_Dip, &cBoard, 11);
	AssertPointer((CPinView*)0x1003, cBoard.GetSymbolPin("3"));
	AssertPointer((CPinView*)0x2008, cBoard.GetSymbolPin("4"));
	AssertKicadSchemBoardPinout("J2 1-8, J3 5-1", KSBN_Dip, &cBoard, 13);
	AssertKicadSchemBoardPinout("J2", KSBN_Connector, &cBoard, 8);
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 7);
	AssertNull(cBoard.GetSymbolPin("1"));
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 0);
	cBoard.Kill();

	//Two pin headers side by side, both drawn pin 1 at the top: down the left one, then up the right.
	cBoard.Init("Down.kicad_sch");
	AddKicadSchemTestConnector(&cBoard, "J1", 4, 30, 10, 2.54, 0x1000);
	AddKicadSchemTestConnector(&cBoard, "J2", 4, 60, 10, 2.54, 0x2000);
	AssertKicadSchemBoardPinout("J1 1-4, J2 4-1", KSBN_Dip, &cBoard, 8);
	AssertPointer((CPinView*)0x1001, cBoard.GetSymbolPin("1"));
	AssertPointer((CPinView*)0x1004, cBoard.GetSymbolPin("4"));
	AssertPointer((CPinView*)0x2004, cBoard.GetSymbolPin("5"));
	AssertPointer((CPinView*)0x2001, cBoard.GetSymbolPin("8"));
	AssertNull(cBoard.GetSymbolPin("0"));
	AssertNull(cBoard.GetSymbolPin("9"));
	AssertNull(cBoard.GetSymbolPin("A1"));
	AssertNull(cBoard.GetSymbolPin("1A"));
	AssertNull(cBoard.GetSymbolPin(""));
	AssertNull(cBoard.GetSymbolPin("99999999999999999999"));
	cBoard.Kill();

	//The right one drawn the other way up, pin 1 at the bottom; the left one is the higher numbered connector.  The
	//boards' pin headers are drawn too, as connectors with no pins, and aren't counted; nor is the board's jack.
	cBoard.Init("Up.kicad_sch");
	AddKicadSchemTestConnector(&cBoard, "J1", 3, 45, 0, 2.54, 0x5000);
	AddKicadSchemTestConnector(&cBoard, "J2", 4, 60, 17.62, -2.54, 0x2000);
	AddKicadSchemTestConnector(&cBoard, "J3", 0, 30, 30, 2.54, 0x3000);
	AddKicadSchemTestConnector(&cBoard, "J4", 0, 60, 30, 2.54, 0x4000);
	AddKicadSchemTestConnector(&cBoard, "J5", 4, 30, 10, 2.54, 0x1000);
	AssertKicadSchemBoardPinout("J5 1-4, J2 1-4", KSBN_Dip, &cBoard, 8);
	AssertPointer((CPinView*)0x1001, cBoard.GetSymbolPin("1"));
	AssertPointer((CPinView*)0x2001, cBoard.GetSymbolPin("5"));
	AssertPointer((CPinView*)0x2004, cBoard.GetSymbolPin("8"));
	cBoard.Kill();

	//Two headers in each column: the upper before the lower down the left, the lower before the upper up the right.
	cBoard.Init("Four.kicad_sch");
	AddKicadSchemTestConnector(&cBoard, "J1", 2, 30, 10, 2.54, 0x1000);
	AddKicadSchemTestConnector(&cBoard, "J2", 2, 30, 20, 2.54, 0x2000);
	AddKicadSchemTestConnector(&cBoard, "J3", 2, 60, 10, 2.54, 0x3000);
	AddKicadSchemTestConnector(&cBoard, "J4", 2, 60, 22.54, -2.54, 0x4000);
	AssertKicadSchemBoardPinout("J1 1-2, J2 1-2, J4 1-2, J3 2-1", KSBN_Dip, &cBoard, 8);
	cBoard.Kill();

	//Not numbered: two sets of connectors add up.
	cBoard.Init("Sets.kicad_sch");
	AddKicadSchemTestConnector(&cBoard, "J1", 4, 30, 10, 2.54, 0x1000);
	AddKicadSchemTestConnector(&cBoard, "J2", 4, 60, 10, 2.54, 0x2000);
	AddKicadSchemTestConnector(&cBoard, "J3", 4, 90, 10, 2.54, 0x3000);
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 8);
	AssertNull(cBoard.GetSymbolPin("1"));

	//Nor are three columns, though one set adds up.
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 12);
	cBoard.Kill();

	//Nor one column, nor two pins at one place, nor pins in a row.
	cBoard.Init("Column.kicad_sch");
	AddKicadSchemTestConnector(&cBoard, "J1", 4, 30, 10, 2.54, 0x1000);
	AddKicadSchemTestConnector(&cBoard, "J2", 4, 30, 40, 2.54, 0x2000);
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 8);
	cBoard.Kill();
	cBoard.Init("Same.kicad_sch");
	AddKicadSchemTestConnector(&cBoard, "J1", 4, 30, 10, 2.54, 0x1000);
	AddKicadSchemTestConnector(&cBoard, "J2", 2, 60, 10, 2.54, 0x2000);
	AddKicadSchemTestConnector(&cBoard, "J3", 2, 60, 12.54, 2.54, 0x3000);
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 8);
	cBoard.Kill();
	cBoard.Init("Row.kicad_sch");
	AddKicadSchemTestConnector(&cBoard, "J1", 4, 30, 10, 0, 0x1000);
	AddKicadSchemTestConnector(&cBoard, "J2", 4, 60, 10, 0, 0x2000);
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 8);
	cBoard.Kill();

	//Nor a connector whose pins' places aren't all known.
	cBoard.Init("Places.kicad_sch");
	AddKicadSchemTestConnector(&cBoard, "J1", 4, 30, 10, 2.54, 0x1000);
	cBoard.AddConnector("J2", 4);
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 8);
	AssertKicadSchemBoardPinout("J1", KSBN_Connector, &cBoard, 4);
	cBoard.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A board's pins numbered by its symbol's Pinout field, whatever its
// connectors, and the fields that are refused.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemBoardPinoutField(void)
{
	CKicadSchemBoard	cBoard;

	//The W65C816 Debug Instruction board's four headers, drawn in a row, and its symbol's 34 pins.
	cBoard.Init("Instruction.kicad_sch");
	AddKicadSchemTestConnector(&cBoard, "J1", 9, 10, 10, 2.54, 0x1000);
	AddKicadSchemTestConnector(&cBoard, "J2", 9, 30, 10, 2.54, 0x2000);
	AddKicadSchemTestConnector(&cBoard, "J3", 8, 50, 10, 2.54, 0x3000);
	AddKicadSchemTestConnector(&cBoard, "J4", 8, 70, 10, 2.54, 0x4000);
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 34);
	AssertKicadSchemBoardPinout("J2 1-9, J1 1-9, J3 1-8, J4 1-8", KSBN_Field, &cBoard, 34, "J2 1-9, J1 1-9, J3 1-8, J4 1-8");
	AssertPointer((CPinView*)0x2001, cBoard.GetSymbolPin("1"));
	AssertPointer((CPinView*)0x2009, cBoard.GetSymbolPin("9"));
	AssertPointer((CPinView*)0x1001, cBoard.GetSymbolPin("10"));
	AssertPointer((CPinView*)0x3001, cBoard.GetSymbolPin("19"));
	AssertPointer((CPinView*)0x4008, cBoard.GetSymbolPin("34"));
	AssertNull(cBoard.GetSymbolPin("35"));
	AssertNull(cBoard.GetSymbolPin("0"));

	//Runs counting down, single pins, a connector in two runs, and spaces as they come.
	AssertKicadSchemBoardPinout("J4 8-1, J2 1, J3 8-1, J1 1, J2 9-2, J1 2-9", KSBN_Field, &cBoard, 34, "  J4 8-1,J2 1 , J3  8 - 1, J1 1, J2 9-2, J1 2-9 ");
	AssertPointer((CPinView*)0x4008, cBoard.GetSymbolPin("1"));
	AssertPointer((CPinView*)0x2001, cBoard.GetSymbolPin("9"));
	AssertPointer((CPinView*)0x3008, cBoard.GetSymbolPin("10"));
	AssertPointer((CPinView*)0x1001, cBoard.GetSymbolPin("18"));
	AssertPointer((CPinView*)0x2009, cBoard.GetSymbolPin("19"));
	AssertPointer((CPinView*)0x1009, cBoard.GetSymbolPin("34"));

	//The field again is the same numbering; without it the connectors can't number them, and with it they can again.
	AssertKicadSchemBoardPinout("J2 1-9, J1 1-9, J3 1-8, J4 1-8", KSBN_Field, &cBoard, 34, "J2 1-9, J1 1-9, J3 1-8, J4 1-8");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 34, "");
	AssertNull(cBoard.GetSymbolPin("1"));
	AssertKicadSchemBoardPinout("J2 1-9, J1 1-9, J3 1-8, J4 1-8", KSBN_Field, &cBoard, 34, "J2 1-9, J1 1-9, J3 1-8, J4 1-8");

	//A field is used whatever the connectors: where one has the symbol's pins, and where they'd number as a DIP's.
	AssertKicadSchemBoardPinout("J1", KSBN_Connector, &cBoard, 9);
	AssertKicadSchemBoardPinout("J2 9-1", KSBN_Field, &cBoard, 9, "J2 9-1");
	AssertKicadSchemBoardPinout("J3 1-8, J4 8-1", KSBN_Dip, &cBoard, 16);
	AssertKicadSchemBoardPinout("J4 1-8, J3 1-8", KSBN_Field, &cBoard, 16, "J4 1-8, J3 1-8");
	AssertPointer((CPinView*)0x4001, cBoard.GetSymbolPin("1"));

	//Refused: too few pins, too many, a connector the board hasn't, a pin a connector hasn't, a pin twice.
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 34, "J2 1-9, J1 1-9, J3 1-8, J4 1-7");
	AssertNull(cBoard.GetSymbolPin("1"));
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 33, "J2 1-9, J1 1-9, J3 1-8, J4 1-8");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 34, "J2 1-9, J1 1-9, J3 1-8, J5 1-8");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 34, "J2 1-9, J1 1-9, J3 1-8, J 1-8");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 34, "J2 1-9, J1 1-9, J3 1-8, J4 2-9");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 34, "J2 1-9, J1 1-9, J3 1-8, J4 0-7");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 34, "J2 1-9, J1 1-9, J3 1-8, J3 1-8");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 9, "J2 1-5, J2 5-8");

	//Refused: fields that don't read.
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 9, "J2");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 9, "J2 ");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 9, "J2 1-");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 9, "J2 -9");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 9, "J2 1-9,");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 9, ",J2 1-9");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 9, "J2 1-9 J1");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 9, "J2 1-4-9");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 9, "J2 a-9");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 9, "J2 1-99999999999");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 9, "1-9");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 9, " ");
	AssertKicadSchemBoardPinout("", KSBN_None, &cBoard, 0, "J2 1-9");
	AssertKicadSchemBoardPinout("J2 1-9", KSBN_Field, &cBoard, 9, "J2 1-9");
	cBoard.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The Power and Reset board drawn three times on a board, each symbol
// with a Pinout field.  B1's doesn't add up: none of its pins is joined,
// though the board's two headers would number as a DIP's.  B2's and B3's
// put the headers the other way round, J3 before J2 and both from pin 1,
// and they're joined so.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicimPinoutField(void)
{
	Ptr<CCircuitFonts>			pFonts;
	CKicadPathVariables			cVariables;
	CCircuitViews				cCircuits;
	CKicadSchemBoardImporter	cImporter;
	CCircuitView*				pcTop;
	CKicadSchemBoard*			pcBoard;
	CSubcircuitInstanceView*	pcInstance;
	CPinView*					pcPin;
	CChars						szPinout;
	CFileUtil					cFileUtil;
	SLogConfig					sLogConfig;

	ObjectsInit();
	pFonts = LoadCircuitFonts(KICAD_SCHEM_LOGICIM_FONTS, CCO_Unknown);
	ORoot()->Add(pFonts);
	InitKicadSchemTestVariables(&cVariables);
	cCircuits.Init();
	cImporter.Init(&cCircuits, &pFonts, &cVariables);
	sLogConfig = gcLogger.SetSilent();  //B1's pins can't be numbered: an error.
	pcTop = cImporter.Import("${_658_COMPUTER_}/Kicad/Library/Pinout/Pinout.kicad_sch");
	gcLogger.SetConfig(&sLogConfig);
	AssertNotNull(pcTop);
	AssertSize(2, cImporter.NumBoards());
	AssertSize(3, cImporter.GetBoardForCircuit(pcTop)->GetCounts()->uiBoards);
	AssertSize(0, cImporter.GetBoardForCircuit(pcTop)->GetCounts()->uiPlaceholders);

	AssertNotNull(pcTop->FindComponent("B1"));
	pcInstance = (CSubcircuitInstanceView*)pcTop->FindComponent("B3");
	AssertNotNull(pcInstance);
	pcBoard = cImporter.GetBoardForCircuit(pcInstance->GetInstanceCircuitView());
	AssertInt(KSBN_Field, pcBoard->GetNumbering());
	szPinout.Init();
	pcBoard->GetPinout(&szPinout);
	AssertString("J3 1-20, J2 1-20", szPinout.Text());
	szPinout.Kill();

	//The symbol's pin 8 is J3's 8, which the board has on nothing, and its pin 29 is J2's 9.
	pcPin = pcBoard->GetSymbolPin("8");
	AssertNotNull(pcPin);
	AssertString("J3-8", pcPin->GetName());
	AssertNotNull(pcInstance->GetPin(pcPin));
	pcPin = pcBoard->GetSymbolPin("29");
	AssertNotNull(pcPin);
	AssertString("J2-9", pcPin->GetName());
	AssertNull(pcBoard->GetSymbolPin("3"));  //J3's 3: 5V.
	AssertNull(pcBoard->GetSymbolPin("27"));  //J2's 7: GND.

	//In the circuit kept, B2 and B3 are wired to each other on all four nets and B1 on none.
	cFileUtil.MakeDir("Output");
	AssertTrue(SaveCircuitsFile(&cCircuits, pcTop, NULL, "Output" _FS_ "Pinout.xml"));
	AssertKicadSchemLogicimExpected("Pinout");

	cImporter.Kill();
	cCircuits.Kill();
	cVariables.Kill();
	ORoot()->Remove(pFonts);
	pFonts = NULL;
	ORoot()->RemoveAll();
	ObjectsFlush();
	ObjectsKill(false);
}


//////////////////////////////////////////////////////////////////////////
//
// The Power and Reset board drawn twice on a board: its symbol's 40 pins
// are over its two 20 pin headers, drawn side by side, and are joined as
// a DIP's, down J2 and up J3 (drawn pin 1 at the bottom).  Its jack and
// the two headers drawn with no pins aren't counted.  The two are wired
// to each other, the one's pin 29 to the other's 32.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicimTwoHeaders(void)
{
	Ptr<CCircuitFonts>			pFonts;
	CKicadPathVariables			cVariables;
	CCircuitViews				cCircuits;
	CKicadSchemBoardImporter	cImporter;
	CCircuitView*				pcTop;
	CKicadSchemBoard*			pcBoard;
	CSubcircuitInstanceView*	pcInstance;
	CPinView*					pcPin;
	CChars						szPinout;
	CFileUtil					cFileUtil;

	ObjectsInit();
	pFonts = LoadCircuitFonts(KICAD_SCHEM_LOGICIM_FONTS, CCO_Unknown);
	ORoot()->Add(pFonts);
	InitKicadSchemTestVariables(&cVariables);
	cCircuits.Init();
	cImporter.Init(&cCircuits, &pFonts, &cVariables);
	pcTop = cImporter.Import("${_658_COMPUTER_}/Kicad/Library/Two Headers/Two Headers.kicad_sch");
	AssertNotNull(pcTop);
	AssertSize(2, cImporter.NumBoards());
	AssertSize(2, cImporter.GetBoardForCircuit(pcTop)->GetCounts()->uiBoards);
	AssertSize(0, cImporter.GetBoardForCircuit(pcTop)->GetCounts()->uiPlaceholders);
	AssertSize(0, cImporter.GetBoardForCircuit(pcTop)->GetCounts()->uiUnconnected);

	pcInstance = (CSubcircuitInstanceView*)pcTop->FindComponent("B1");
	AssertNotNull(pcInstance);
	AssertString("Power and Reset", pcInstance->GetInstanceCircuitView()->GetTypeName());
	pcBoard = cImporter.GetBoardForCircuit(pcInstance->GetInstanceCircuitView());
	AssertSize(5, pcBoard->NumConnectors());
	AssertNull(pcBoard->FindConnector(40));
	AssertInt(KSBN_Dip, pcBoard->GetNumbering());
	szPinout.Init();
	pcBoard->GetPinout(&szPinout);
	AssertString("J2 1-20, J3 1-20", szPinout.Text());
	szPinout.Kill();

	//The symbol's pin 8 is J2's 8 and its pin 29 J3's 9.  The symbol calls its pin 29 the 3V reset and its pin 32 the
	//5V one; the board has them the other way round, and they are joined as the board has them.
	pcPin = pcBoard->GetSymbolPin("8");
	AssertNotNull(pcPin);
	AssertString("~{Reset} SW", pcPin->GetName());
	AssertNotNull(pcInstance->GetPin(pcPin));
	pcPin = pcBoard->GetSymbolPin("29");
	AssertNotNull(pcPin);
	AssertString("~{Reset}_{5V}", pcPin->GetName());
	AssertNotNull(pcInstance->GetPin(pcPin));
	pcPin = pcBoard->GetSymbolPin("32");
	AssertNotNull(pcPin);
	AssertString("~{Reset}_{3.3V}", pcPin->GetName());
	AssertNull(pcBoard->GetSymbolPin("3"));  //5V.
	AssertNull(pcBoard->GetSymbolPin("7"));  //GND.

	cFileUtil.MakeDir("Output");
	AssertTrue(SaveCircuitsFile(&cCircuits, pcTop, NULL, "Output" _FS_ "Two Headers.xml"));
	AssertKicadSchemLogicimExpected("Two Headers");

	cImporter.Kill();
	cCircuits.Kill();
	cVariables.Kill();
	ORoot()->Remove(pFonts);
	pFonts = NULL;
	ORoot()->RemoveAll();
	ObjectsFlush();
	ObjectsKill(false);
}


//////////////////////////////////////////////////////////////////////////
//
// KiCad's path variables, from kicad_common.json's text.
//
//////////////////////////////////////////////////////////////////////////
void TestKicadPathVariables(void)
{
	CKicadPathVariables	cVariables;
	CChars				szPath;
	CChars				szRoot;
	CChars				szExpected;
	CFileUtil			cFileUtil;
	SLogConfig			sLogConfig;

	cVariables.Init();
	AssertTrue(cVariables.ReadKicadCommon("{ \"api\": { \"enable_server\": false }, \"environment\": { \"show_warning_dialog\": true, \"vars\": { \"KICAD_TEST_A\": \"D:\\\\Boards\", \"KICAD_TEST_B\": \"\\u0041/B\" } }, \"x\": null }"));
	AssertString("D:\\Boards", cVariables.Get("KICAD_TEST_A"));
	AssertString("A/B", cVariables.Get("KICAD_TEST_B"));
	AssertTrue(cVariables.Get("KICAD_TEST_C") == NULL);
	cVariables.Set("KICAD_TEST_A", "Here");
	AssertString("Here", cVariables.Get("KICAD_TEST_A"));
	AssertTrue(cVariables.ReadKicadCommon("{ \"environment\": { \"vars\": null } }"));
	AssertFalse(cVariables.ReadKicadCommon("{ \"environment\": { \"vars\": [ 1 ] } }"));
	AssertFalse(cVariables.ReadKicadCommon("{ }"));

	//Put in, collapsed, and relative to the schematic that names it.
	szRoot.Init();
	cFileUtil.CurrentDirectory(&szRoot);
	cVariables.Set("KICAD_TEST_ROOT", szRoot.Text());
	AssertTrue(cVariables.Resolve("${KICAD_TEST_ROOT}/A/../B/C.kicad_sch", NULL, &szPath));
	szExpected.Init(szRoot);
	szExpected.Append(_FS_ "B" _FS_ "C.kicad_sch");
	AssertString(szExpected.Text(), szPath.Text());
	szExpected.Kill();
	szPath.Kill();
	szExpected.Init(szRoot);
	szExpected.Append(_FS_ "B" _FS_ "C.kicad_sch");
	AssertTrue(cVariables.Resolve("../D/E.kicad_sch", szExpected.Text(), &szPath));
	szExpected.Set(szRoot);
	szExpected.Append(_FS_ "D" _FS_ "E.kicad_sch");
	AssertString(szExpected.Text(), szPath.Text());
	szExpected.Kill();
	szPath.Kill();
	sLogConfig = gcLogger.SetSilent();  //An unset variable is an error.
	AssertFalse(cVariables.Resolve("${KICAD_TEST_UNSET}/A.kicad_sch", NULL, &szPath));
	gcLogger.SetConfig(&sLogConfig);
	szRoot.Kill();
	cVariables.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void TestKicadSchemLogicim(void)
{
	BeginTests();
	DataIOInit();
	DataMemoryInit();

	TestKicadSchemLogicFunction();
	TestKicadSchemLogicimNames();
	TestKicadSchemSubnetGraph();
	TestKicadSchemLogicimConvert();
	TestKicadPathVariables();
	TestKicadSchemLogicimBoards();
	TestKicadSchemLogicimBoardsFromLibrary();
	TestKicadSchemBoardNumbering();
	TestKicadSchemLogicimTwoHeaders();
	TestKicadSchemBoardPinoutField();
	TestKicadSchemLogicimPinoutField();
	TestKicadSchemLogicimBoardFaults();
	TestKicadSchemLogicimFamilyFaults();
	TestKicadSchemLogicimMemories();
	TestKicadSchemLogicimChips();
	TestKicadSchemLogicimPeripherals();
	TestKicadSchemLogicimSeriesResistors();
	TestKicadSchemLogicimSwitches();
	TestKicadSchemLogicimCounters();
	TestKicadSchemLogicimSheets();
	TestKicadSchemLogicimBoardsJobs();
	TestKicadSchemLogicimBoardsCancelled();

	DataMemoryKill();
	DataIOKill();
	TestStatistics();
}

