/** ---------------- COPYRIGHT NOTICE, DISCLAIMER, and LICENSE ------------- **

Copyright (c) 2026 Andrew Paterson

This file is part of The Codaphela Project: Codaphela LogicimLib

Codaphela LogicimLib is free software: you can redistribute it and/or modify
it under the terms of the GNU Lesser General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Codaphela LogicimLib is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU Lesser General Public License for more details.

You should have received a copy of the GNU Lesser General Public License
along with Codaphela LogicimLib.  If not, see <http://www.gnu.org/licenses/>.

** ------------------------------------------------------------------------ **/
#include "BaseLib/ArrayRecords.h"
#include "BaseLib/ConstructorCall.h"
#include "BaseLib/StringHelper.h"
#include "StandardLib/Objects.h"
#include "MicroprocessorLib/LongTime.h"
#include "MicroprocessorLib/Pin.h"
#include "CircuitViews.h"
#include "IntegratedCircuitView.h"
#include "Radix.h"
#include "SubcircuitInstanceView.h"
#include "InstancePath.h"
#include "CircuitTestRun.h"


#define CIRCUIT_TEST_LOW_IN		0.8f
#define CIRCUIT_TEST_HIGH_IN	2.0f


//////////////////////////////////////////////////////////////////////////
//
// The circuit that what szName names is in, with the instances on the way
// to it: that of the longest path before a slash in it, or pcCircuit itself.
// *pszRest is the name after the path.  A pin's name can have a slash too.
//
//////////////////////////////////////////////////////////////////////////
static CCircuitView* FindTestedCircuit(CCircuitView* pcCircuit, const char* szName, CArrayCircuitInstanceViewPtr* papcPath, const char** pszRest)
{
	CCircuitView*	pcFound;
	CChars			szPath;
	size			i;

	for (i = strlen(szName); i > 0; i--)
	{
		if (szName[i - 1] == '/')
		{
			papcPath->ReInit();
			szPath.Init(szName, 0, i - 1);
			pcFound = FindInstancePath(pcCircuit, szPath.Text(), papcPath);
			szPath.Kill();
			if (pcFound != NULL)
			{
				*pszRest = &szName[i];
				return pcFound;
			}
		}
	}
	papcPath->ReInit();
	*pszRest = szName;
	return pcCircuit;
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit's part of the name that a person works or reads, a switch or
// a display.  NULL if it has none.
//
//////////////////////////////////////////////////////////////////////////
static CComponentView* FindPanelPart(CCircuitView* pcCircuit, const char* szName)
{
	size	i;

	for (i = 0; i < pcCircuit->NumComponents(); i++)
	{
		//noinspection HelperBypassed: compares names, not paths, which IsSamePath compares as the system does.
		if ((pcCircuit->GetComponent(i)->NumPanelBits() > 0) && (StringCompare(pcCircuit->GetComponent(i)->GetName(), szName) == 0))
		{
			return pcCircuit->GetComponent(i);
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The pins that a column's szPins names, the least significant first, one
// that is a bus as many times as its bits, and the instances on the way to
// the circuit they're in, with a line in paszErrors for each that isn't
// there.  *ppcPanel is the part it names if that is one a person works or
// reads, and then there are no pins.
//
//////////////////////////////////////////////////////////////////////////
static void GetTestPinViews(CCircuitView* pcCircuit, const char* szPins, CArrayTemplatePtr<CPinView>* papcPins, CComponentView** ppcPanel, CArrayCircuitInstanceViewPtr* papcPath, CArrayChars* paszErrors)
{
	const char*					szNames;
	CArrayTemplatePtr<CPinView>	apcCircuit;
	CArrayChars					aszNames;
	CPinView*					pcPin;
	CCircuitView*				pcFound;
	size						i;
	size						j;

	*ppcPanel = NULL;
	apcCircuit.Init();
	pcFound = FindTestedCircuit(pcCircuit, szPins, papcPath, &szNames);
	GetCircuitPinViews(pcFound, &apcCircuit);
	aszNames.Init();
	GetCircuitTestPins(szNames, &aszNames);
	for (i = 0; i < aszNames.NumElements(); i++)
	{
		pcPin = NULL;
		for (j = 0; (j < apcCircuit.NumElements()) && (pcPin == NULL); j++)
		{
			//noinspection HelperBypassed: compares names, not paths, which IsSamePath compares as the system does.
			pcPin = (StringCompare(apcCircuit.GetPtr(j)->GetName(), aszNames.GetText(i)) == 0) ? apcCircuit.GetPtr(j) : NULL;
		}
		for (j = 0; (pcPin != NULL) && (j < (size)pcPin->GetBitWidth()); j++)
		{
			papcPins->Add(pcPin);
		}
		if ((pcPin == NULL) && (aszNames.NumElements() == 1))
		{
			*ppcPanel = FindPanelPart(pcFound, szNames);
		}
		if ((pcPin == NULL) && (*ppcPanel == NULL))
		{
			//The path that was found, if any, and the pin.
			paszErrors->Add(szPins, 0, (size)(szNames - szPins))->AppendList(aszNames.GetText(i), " isn't a pin of the circuit.", NULL);
		}
	}
	aszNames.Kill();
	apcCircuit.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The part of a test's path, a component's name after the path to the
// circuit it's in, "CPU/U3".  NULL if there's none.
//
//////////////////////////////////////////////////////////////////////////
static CComponentView* FindTestPart(CCircuitView* pcCircuit, const char* szPath, CArrayCircuitInstanceViewPtr* papcPath)
{
	CCircuitView*	pcFound;
	const char*		szName;
	size			i;

	pcFound = FindTestedCircuit(pcCircuit, szPath, papcPath, &szName);
	for (i = 0; i < pcFound->NumComponents(); i++)
	{
		//noinspection HelperBypassed: compares names, not paths, which IsSamePath compares as the system does.
		if (StringCompare(pcFound->GetComponent(i)->GetName(), szName) == 0)
		{
			return pcFound->GetComponent(i);
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Those of pcCircuit's, in the circuit the path goes to, as GetCircuitTestParts
// has them.
//
//////////////////////////////////////////////////////////////////////////
static void AddTestParts(CCircuitView* pcTop, CCircuitView* pcCircuit, const char* szPath, CArrayChars* paszPaths, CArrayInt* paiChanges)
{
	CArrayCircuitInstanceViewPtr	apcPath;
	CComponentView*					pcView;
	CCircuitInstanceView*			pcInstance;
	CChars							szPart;
	CChars							szName;
	size							i;

	for (i = 0; i < pcCircuit->NumComponents(); i++)
	{
		pcView = pcCircuit->GetComponent(i);
		pcInstance = pcView->GetCircuitInstanceView();
		if ((pcInstance != NULL) && (pcInstance->GetInstanceCircuitView() != NULL))
		{
			szName.Init(pcView->GetName());
			szName.Replace("/", "\\/");
			szPart.Init(szPath);
			szPart.AppendList(szName.Text(), "/", NULL);
			AddTestParts(pcTop, pcInstance->GetInstanceCircuitView(), szPart.Text(), paszPaths, paiChanges);
			szPart.Kill();
			szName.Kill();
		}
		else if (pcView->GetTestChange() != CTC_None)
		{
			szPart.Init(szPath);
			szPart.Append(pcView->GetName());
			apcPath.Init();
			if (FindTestPart(pcTop, szPart.Text(), &apcPath) == pcView)
			{
				paszPaths->Add(szPart.Text());
				paiChanges->Add(pcView->GetTestChange());
			}
			apcPath.Kill();
			szPart.Kill();
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The parts of the circuit, and of those in it, that a test can say are
// otherwise, by their paths, and what of each (ECircuitTestChange).  One of
// the same name as another before it has no path, and isn't among them.
//
//////////////////////////////////////////////////////////////////////////
void GetCircuitTestParts(CCircuitView* pcCircuit, CArrayChars* paszPaths, CArrayInt* paiChanges)
{
	AddTestParts(pcCircuit, pcCircuit, "", paszPaths, paiChanges);
}


//////////////////////////////////////////////////////////////////////////
//
// A line for each pin or part that a test of the file's names and its
// circuit hasn't, as when a board is converted again.
//
//////////////////////////////////////////////////////////////////////////
void GetTestsGone(CCircuitViews* pcCircuits, SProjectFile* psFile, CArrayChars* paszGone)
{
	CArrayTemplatePtr<CPinView>		apcPins;
	CArrayCircuitInstanceViewPtr	apcPath;
	CArrayChars						aszErrors;
	SCircuitTest*					psTest;
	CCircuitView*					pcCircuit;
	CComponentView*					pcPanel;
	size							i;
	size							j;

	for (i = 0; i < psFile->cTests.NumTests(); i++)
	{
		psTest = psFile->cTests.GetTest(i);
		aszErrors.Init();
		apcPath.Init();
		pcCircuit = pcCircuits->Get(psFile, psTest->szCircuit.Text());
		if (pcCircuit == NULL)
		{
			aszErrors.Add("")->AppendList("there is no circuit ", psTest->szCircuit.Text(), ".", NULL);
		}
		for (j = 0; (pcCircuit != NULL) && (j < psTest->asColumns.NumElements()); j++)
		{
			apcPins.Init();
			GetTestPinViews(pcCircuit, psTest->asColumns.Get(j)->szPins.Text(), &apcPins, &pcPanel, &apcPath, &aszErrors);
			apcPins.Kill();
		}
		for (j = 0; (pcCircuit != NULL) && (j < psTest->asParts.NumElements()); j++)
		{
			if (FindTestPart(pcCircuit, psTest->asParts.Get(j)->szPath.Text(), &apcPath) == NULL)
			{
				aszErrors.Add("")->AppendList("there is no part ", psTest->asParts.Get(j)->szPath.Text(), ".", NULL);
			}
		}
		apcPath.Kill();
		for (j = 0; j < aszErrors.NumElements(); j++)
		{
			paszGone->Add("")->AppendList("Test ", psTest->szName.Text(), ": ", aszErrors.GetText(j), NULL);
		}
		aszErrors.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Whether a column can be of szPins, with why not appended to pszReason:
// each of them must be a pin of the circuit, or it a part to work or read.
//
//////////////////////////////////////////////////////////////////////////
bool CheckCircuitTestPins(CCircuitView* pcCircuit, const char* szPins, CChars* pszReason)
{
	CArrayTemplatePtr<CPinView>		apcPins;
	CArrayCircuitInstanceViewPtr	apcPath;
	CArrayChars						aszErrors;
	CComponentView*					pcPanel;
	bool							bResult;

	apcPins.Init();
	apcPath.Init();
	aszErrors.Init();
	GetTestPinViews(pcCircuit, szPins, &apcPins, &pcPanel, &apcPath, &aszErrors);
	if (apcPins.NumElements() > RADIX_MAX_BIT_WIDTH)
	{
		aszErrors.Add("")->AppendList(szPins, " is too many pins for a column.", NULL);
	}
	bResult = aszErrors.NumElements() == 0;
	pszReason->Append(bResult ? "" : aszErrors.GetText(0));
	aszErrors.Kill();
	apcPath.Kill();
	apcPins.Kill();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// How many bits a column of szPins has: the pins that are there, or its part's.
//
//////////////////////////////////////////////////////////////////////////
size GetCircuitTestWidth(CCircuitView* pcCircuit, const char* szPins)
{
	CArrayTemplatePtr<CPinView>		apcPins;
	CArrayCircuitInstanceViewPtr	apcPath;
	CArrayChars						aszErrors;
	CComponentView*					pcPanel;
	size							uiWidth;

	apcPins.Init();
	apcPath.Init();
	aszErrors.Init();
	GetTestPinViews(pcCircuit, szPins, &apcPins, &pcPanel, &apcPath, &aszErrors);
	uiWidth = (pcPanel != NULL) ? pcPanel->NumPanelBits() : apcPins.NumElements();
	aszErrors.Kill();
	apcPath.Kill();
	apcPins.Kill();
	return uiWidth;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether a board's pin has only its connector's name, "J1-15": its
// schematic gives it no signal's.
//
//////////////////////////////////////////////////////////////////////////
static bool IsPinUnnamed(CPinView* pcPin)
{
	CChars		szReference;
	const char*	szDash;
	bool		bUnnamed;

	szDash = strrchr(pcPin->GetName(), '-');
	if (szDash == NULL)
	{
		return false;
	}
	szReference.Init(pcPin->GetName(), 0, (size)(szDash - pcPin->GetName()));
	bUnnamed = pcPin->IsConnectorPin(szReference.Text(), &szDash[1]);
	szReference.Kill();
	return bUnnamed;
}


//////////////////////////////////////////////////////////////////////////
//
// Columns for the circuit's pins, those of a bus in one (see
// GroupCircuitTestPins).  A board's pins without a signal's name are left
// out.
//
//////////////////////////////////////////////////////////////////////////
void AddCircuitTestColumns(SCircuitTest* psTest, CCircuitView* pcCircuit)
{
	CArrayTemplatePtr<CPinView>	apcPins;
	CArrayChars					aszNames;
	CArrayChars					aszColumns;
	size						i;

	apcPins.Init();
	aszNames.Init();
	aszColumns.Init();
	GetCircuitPinViews(pcCircuit, &apcPins);
	for (i = 0; i < apcPins.NumElements(); i++)
	{
		if (!IsPinUnnamed(apcPins.GetPtr(i)))
		{
			aszNames.Add(apcPins.GetPtr(i)->GetName());
		}
	}
	GroupCircuitTestPins(&aszNames, &aszColumns);
	for (i = 0; i < aszColumns.NumElements(); i++)
	{
		psTest->AddColumn(aszColumns.GetText(i));
	}
	aszColumns.Kill();
	aszNames.Kill();
	apcPins.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Its pins are added after.
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTestDriver::Init(SCircuitTestColumn* psColumn)
{
	apcPins.Init();
	pcPanel = NULL;
	pcPanelPart = NULL;
	uiPanelDrawn = 0;
	pcViewPath = NULL;
	cLevels.Init(psColumn->fVolts, CIRCUIT_TEST_LOW_IN, CIRCUIT_TEST_HIGH_IN, 0.0f, psColumn->fVolts, NanosecondsToTime((int64)CIRCUIT_TEST_DRIVE_TIME), NanosecondsToTime((int64)CIRCUIT_TEST_DRIVE_TIME));
	pcConstant = NULL;
	apcSupplies.Init();
	uiValue = 0;
	bDriving = false;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTestDriver::Kill(CCircuitSimulation* pcSimulation)
{
	CArrayTemplatePtr<CTrace>	apcTraces;
	size						i;

	if (pcConstant != NULL)
	{
		apcTraces.Init();
		apcTraces.Add(pcConstant->GetPins()->GetVoltageCommon()->GetTrace());
		apcTraces.Add(pcConstant->GetPins()->GetVoltageGround()->GetTrace());
		DestroySimulatedComponent(pcConstant, pcSimulation);
		for (i = 0; i < apcSupplies.NumElements(); i++)
		{
			DestroySimulatedComponent(apcSupplies.GetPtr(i), pcSimulation);
		}
		for (i = 0; i < apcTraces.NumElements(); i++)
		{
			pcSimulation->GetCircuit()->RemoveTrace(apcTraces.GetPtr(i));
		}
		apcTraces.Kill();
	}
	apcSupplies.Kill();
	cLevels.Kill();
	apcPins.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
size SCircuitTestDriver::NumBits(void) { return (pcPanel != NULL) ? pcPanel->NumPanelBits() : apcPins.NumElements(); }


//////////////////////////////////////////////////////////////////////////
//
// Pins are driven and read.  A switch is only set, and a display only read.
//
//////////////////////////////////////////////////////////////////////////
bool SCircuitTestDriver::CanBe(ECircuitTestCell eCell)
{
	if ((pcPanel == NULL) || (eCell == CTC_Same) || (eCell == CTC_LetGo))
	{
		return true;
	}
	return pcPanel->IsPanelInput() ? (eCell == CTC_Drive) || (eCell == CTC_Clock) : eCell == CTC_Expect;
}


//////////////////////////////////////////////////////////////////////////
//
// The pins at the value from here on.  Those that are there already are
// left.
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTestDriver::Drive(CTimeline* pcTimeline, uint64 uiNewValue)
{
	size	i;

	if (pcPanel != NULL)
	{
		pcPanel->SetPanel(pcTimeline, pcPanelPart, uiNewValue);
	}
	for (i = 0; i < apcPins.NumElements(); i++)
	{
		if (!bDriving || ((((uiNewValue ^ uiValue) >> i) & 1) != 0))
		{
			pcConstant->GetConstantPins()->GetOutput(i)->WriteBool(pcTimeline, ((uiNewValue >> i) & 1) != 0);
		}
	}
	uiValue = uiNewValue;
	bDriving = true;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the row's cell drives the pins to anything else than they are, or lets
// go of them.
//
//////////////////////////////////////////////////////////////////////////
bool SCircuitTestDriver::IsChange(SCircuitTestCell* psCell)
{
	if (psCell->eCell == CTC_Drive)
	{
		return !bDriving || (psCell->uiValue != uiValue);
	}
	return (psCell->eCell == CTC_Clock) ? !bDriving : (bDriving && (psCell->eCell != CTC_Same));
}


//////////////////////////////////////////////////////////////////////////
//
// A switch goes back to how it's drawn.
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTestDriver::LetGo(CTimeline* pcTimeline)
{
	size	i;

	if ((pcPanel != NULL) && bDriving)
	{
		pcPanel->SetPanel(pcTimeline, pcPanelPart, uiPanelDrawn);
	}
	for (i = 0; (i < apcPins.NumElements()) && bDriving; i++)
	{
		pcConstant->GetConstantPins()->GetOutput(i)->WriteImpedance(pcTimeline);
	}
	bDriving = false;
}


//////////////////////////////////////////////////////////////////////////
//
// The pin's first port's: each pin of a bus is a view of its own, or a bit of
// one that is a bus.
//
//////////////////////////////////////////////////////////////////////////
CTrace* SCircuitTestDriver::GetTrace(size uiPin, CCircuitSimulation* pcSimulation)
{
	CPin*	pcPin;
	size	uiBit;

	pcPin = (pcViewPath != NULL) ? (CPin*)apcPins.GetPtr(uiPin)->GetComponent(pcViewPath, pcSimulation) : NULL;
	uiBit = uiPin - apcPins.Find(apcPins.GetPtr(uiPin));
	return (pcPin != NULL) ? pcPin->GetTracePort(uiBit)->GetTrace() : NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// A value for each pin, or each segment of a display.
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTestDriver::Read(CCircuitSimulation* pcSimulation, STraceValue* asValues)
{
	CPin*	pcPin;
	uint64	uiPanel;
	size	i;

	uiPanel = (pcPanel != NULL) ? pcPanel->GetPanel(pcPanelPart, pcSimulation->GetTime()) : 0;
	for (i = 0; (pcPanel != NULL) && (i < NumBits()); i++)
	{
		asValues[i].Init((((uiPanel >> i) & 1) != 0) ? TV_High : TV_Low);
	}
	for (i = 0; i < apcPins.NumElements(); i++)
	{
		pcPin = (CPin*)apcPins.GetPtr(i)->GetComponent(pcViewPath, pcSimulation);
		asValues[i] = apcPins.GetPtr(i)->ReadPortValue(pcPin, pcPin->GetTracePort(i - apcPins.Find(apcPins.GetPtr(i))), pcSimulation->GetTime());
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Whether nothing drives any of the pins, though a pull may hold them.
//
//////////////////////////////////////////////////////////////////////////
bool SCircuitTestDriver::IsFloating(CCircuitSimulation* pcSimulation)
{
	size	i;

	for (i = 0; i < apcPins.NumElements(); i++)
	{
		if (GetTrace(i, pcSimulation)->HasStrongDriver(pcSimulation->GetTime()))
		{
			return false;
		}
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTestRead::Kill(void) { szRead.Kill(); }


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTestRowResult::Init(size uiColumns)
{
	SCircuitTestRead*	psRead;
	size				i;

	eResult = CTRS_NotRun;
	iStarted = -1;
	bUnsettled = false;
	asReads.Init();
	for (i = 0; i < uiColumns; i++)
	{
		psRead = asReads.Add();
		psRead->szRead.Init();
		psRead->bWrong = false;
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitTestRowResult::Kill(void)
{
	KillRecords(&asReads);
}


//////////////////////////////////////////////////////////////////////////
//
// Puts a driver on each column's pins, driving nothing yet.  If a pin isn't
// there, or a cell can't be read, none are and the test can't run (see
// GetError).
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestRun::Init(SCircuitTest* psTest, CCircuitView* pcCircuit, CViewPath* pcViewPath, CCircuitSimulation* pcSimulation)
{
	SCircuitTestDriver*	psDriver;
	size				i;
	size				j;

	msTest.Init(psTest);
	mpcSimulation = pcSimulation;
	mpcViewPath = pcViewPath;
	mapsDrivers.Init();
	masResults.Init();
	mszError.Init();
	mePhase = CTP_PoweringUp;
	miPhaseStart = pcSimulation->GetTime();
	muiRow = 0;
	muiRowsWanted = 0;
	mbSettled = false;
	mcWatch.Init();

	for (i = 0; i < msTest.asRows.NumElements(); i++)
	{
		masResults.Add()->Init(msTest.asColumns.NumElements());
	}
	for (i = 0; i < msTest.asColumns.NumElements(); i++)
	{
		psDriver = NewMalloc<SCircuitTestDriver>();
		psDriver->Init(msTest.asColumns.Get(i));
		mapsDrivers.Add(psDriver);
	}
	CheckTest(pcCircuit);
	for (i = 0; (i < mapsDrivers.NumElements()) && CanRun(); i++)
	{
		psDriver = mapsDrivers.GetPtr(i);
		if (psDriver->pcPanel != NULL)
		{
			continue;
		}
		psDriver->pcConstant = &OTMalloc<CConstant>(pcSimulation->GetSubcircuitTopSimulation(), "", OTMalloc<CConstantPins>(&psDriver->cLevels, psDriver->apcPins.NumElements()), 0);
		AddImplicitSupply(pcSimulation->GetSubcircuitTopSimulation(), psDriver->pcConstant->GetPins()->GetVoltageCommon(), msTest.asColumns.Get(i)->fVolts, &psDriver->apcSupplies);
		AddImplicitSupply(pcSimulation->GetSubcircuitTopSimulation(), psDriver->pcConstant->GetPins()->GetVoltageGround(), 0.0f, &psDriver->apcSupplies);
		for (j = 0; j < psDriver->apcPins.NumElements(); j++)
		{
			psDriver->pcConstant->GetConstantPins()->GetOutput(j)->ConnectLive(psDriver->GetTrace(j, pcSimulation), pcSimulation->GetTimeline());
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestRun::Kill(void)
{
	SCircuitTestDriver*	psDriver;
	size				i;

	mcWatch.Kill();
	for (i = 0; i < mapsDrivers.NumElements(); i++)
	{
		psDriver = mapsDrivers.GetPtr(i);
		psDriver->Kill(mpcSimulation);
		SafeFree(psDriver);
	}
	mapsDrivers.Kill();
	KillRecords(&masResults);
	mszError.Kill();
	msTest.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Finds each column's pins, changes the test's parts, and reads each cell
// once, for the errors.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestRun::CheckTest(CCircuitView* pcCircuit)
{
	SCircuitTestDriver*				psDriver;
	CArrayCircuitInstanceViewPtr	apcPath;
	CArrayChars						aszErrors;
	size							i;
	size							j;

	aszErrors.Init();
	apcPath.Init();
	for (i = 0; i < mapsDrivers.NumElements(); i++)
	{
		psDriver = mapsDrivers.GetPtr(i);
		GetTestPinViews(pcCircuit, msTest.asColumns.Get(i)->szPins.Text(), &psDriver->apcPins, &psDriver->pcPanel, &apcPath, &aszErrors);
		psDriver->pcViewPath = mpcViewPath->GetDescendant(&apcPath);
		if (psDriver->pcPanel != NULL)
		{
			psDriver->pcPanelPart = (psDriver->pcViewPath != NULL) ? psDriver->pcPanel->GetComponent(psDriver->pcViewPath, mpcSimulation) : NULL;
			if (psDriver->pcPanelPart == NULL)
			{
				aszErrors.Add("")->AppendList(msTest.asColumns.Get(i)->szPins.Text(), " isn't simulated.", NULL);
				continue;
			}
			psDriver->uiPanelDrawn = psDriver->pcPanel->GetPanel(psDriver->pcPanelPart, mpcSimulation->GetTime());
		}
		for (j = 0; j < psDriver->apcPins.NumElements(); j++)
		{
			if (psDriver->GetTrace(j, mpcSimulation) == NULL)
			{
				aszErrors.Add("")->AppendList(psDriver->apcPins.GetPtr(j)->GetName(), " isn't joined to anything.", NULL);
			}
		}
		if (psDriver->apcPins.NumElements() > RADIX_MAX_BIT_WIDTH)
		{
			aszErrors.Add("")->AppendList(msTest.asColumns.Get(i)->szPins.Text(), " is too many pins for a column.", NULL);
		}
	}
	apcPath.Kill();
	ChangeParts(pcCircuit, &aszErrors);
	if (aszErrors.NumElements() == 0)
	{
		CheckCells(&aszErrors);
	}
	aszErrors.Join(&mszError, "\n");
	aszErrors.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The test's parts as it says they are, with a line in paszErrors for each
// that can't be.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestRun::ChangeParts(CCircuitView* pcCircuit, CArrayChars* paszErrors)
{
	CArrayCircuitInstanceViewPtr	apcPath;
	SCircuitTestPart*				psPart;
	CComponentView*					pcView;
	CViewPath*						pcViewPath;
	CCircuitComponent*				pcComponent;
	CChars							szReason;
	size							i;

	apcPath.Init();
	for (i = 0; i < msTest.asParts.NumElements(); i++)
	{
		psPart = msTest.asParts.Get(i);
		pcView = FindTestPart(pcCircuit, psPart->szPath.Text(), &apcPath);
		pcViewPath = mpcViewPath->GetDescendant(&apcPath);
		pcComponent = ((pcView != NULL) && (pcViewPath != NULL)) ? pcView->GetComponent(pcViewPath, mpcSimulation) : NULL;
		szReason.Init();
		if (pcComponent == NULL)
		{
			szReason.Set("there is no such part");
		}
		if ((pcComponent == NULL) || !pcView->ChangeForTest(pcComponent, psPart, &szReason))
		{
			paszErrors->Add("")->AppendList("Part ", psPart->szPath.Text(), ": ", szReason.Text(), ".", NULL);
		}
		szReason.Kill();
	}
	apcPath.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestRun::CheckCells(CArrayChars* paszErrors)
{
	SCircuitTestCell	sCell;
	CChars*				pszError;
	CChars				szFault;
	size				i;
	size				j;

	for (i = 0; i < msTest.asRows.NumElements(); i++)
	{
		for (j = 0; j < mapsDrivers.NumElements(); j++)
		{
			szFault.Init();
			if (sCell.Parse(msTest.asRows.Get(i)->aszCells.GetText(j), mapsDrivers.GetPtr(j)->NumBits(), &szFault) && !mapsDrivers.GetPtr(j)->CanBe(sCell.eCell))
			{
				szFault.Set(mapsDrivers.GetPtr(j)->pcPanel->IsPanelInput() ? "a switch is only set" : "a display is only read");
			}
			if (!szFault.Empty())
			{
				pszError = paszErrors->Add("Row ");
				pszError->Append(i + 1);
				pszError->AppendList(", ", msTest.asColumns.Get(j)->szPins.Text(), ": ", szFault.Text(), ".", NULL);
			}
			szFault.Kill();
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitTestRun::CanRun(void) const { return mszError.Empty(); }
const char* CCircuitTestRun::GetError(void) const { return mszError.Text(); }
SCircuitTest* CCircuitTestRun::GetTest(void) { return &msTest; }
size CCircuitTestRun::NumRowsRun(void) const { return muiRow; }
SCircuitTestRowResult* CCircuitTestRun::GetResult(size uiRow) { return masResults.SafeGet(uiRow); }
bool CCircuitTestRun::IsRunning(void) const { return CanRun() && (muiRow < muiRowsWanted); }
CSignalWatch* CCircuitTestRun::GetSignalWatch(void) { return &mcWatch; }
CCircuitSimulation* CCircuitTestRun::GetSimulation(void) const { return mpcSimulation; }
CViewPath* CCircuitTestRun::GetViewPath(void) const { return mpcViewPath; }


//////////////////////////////////////////////////////////////////////////
//
// The row that was running at the time, the earlier if one began then: a row
// changes nothing until its drivers have.
//
//////////////////////////////////////////////////////////////////////////
size CCircuitTestRun::GetRowAt(int64 iTime)
{
	size	uiRow;

	uiRow = 0;
	while ((uiRow + 1 < masResults.NumElements()) && (masResults.Get(uiRow + 1)->iStarted >= 0) && (masResults.Get(uiRow + 1)->iStarted < iTime))
	{
		uiRow++;
	}
	return uiRow;
}


//////////////////////////////////////////////////////////////////////////
//
// Failed if it can't run or any row that has run failed, and passed once
// every row has.
//
//////////////////////////////////////////////////////////////////////////
ECircuitTestResult CCircuitTestRun::GetResult(void)
{
	size	i;

	for (i = 0; i < muiRow; i++)
	{
		if (masResults.Get(i)->eResult == CTRS_Failed)
		{
			return CTRS_Failed;
		}
	}
	if (!CanRun())
	{
		return CTRS_Failed;
	}
	return (muiRow == masResults.NumElements()) ? CTRS_Passed : CTRS_NotRun;
}


//////////////////////////////////////////////////////////////////////////
//
// Step then runs until uiRows of the table have been.  Those that have
// already aren't run again.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestRun::RunTo(size uiRows)
{
	muiRowsWanted = (uiRows < masResults.NumElements()) ? uiRows : masResults.NumElements();
	if (IsRunning() && (mePhase == CTP_Driven) && (miPhaseStart < 0))
	{
		BeginRow();
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestRun::RunAll(void)
{
	RunTo(masResults.NumElements());
	while (Step(MAX_SIZE))
	{
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Runs up to so many of the simulation's times.  True if there's more to do
// to get to the row that is wanted.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitTestRun::Step(size uiEvents)
{
	while (IsRunning() && (uiEvents > 0))
	{
		if (RunPhase(&uiEvents))
		{
			EndPhase();
		}
	}
	return IsRunning();
}


//////////////////////////////////////////////////////////////////////////
//
// How long the phase has, 0 if it's until the circuit settles.
//
//////////////////////////////////////////////////////////////////////////
int64 CCircuitTestRun::GetPhaseTime(void)
{
	int64	iTime;

	if ((mePhase == CTP_PoweringUp) || (mePhase == CTP_Settling))
	{
		return 0;
	}
	iTime = msTest.asRows.Get(muiRow)->iTime;
	return ((iTime > 0) && HasClocks()) ? (iTime + 2) / 3 : iTime;
}


//////////////////////////////////////////////////////////////////////////
//
// When the last pin that a pull is taking to its level gets there, but no
// later than iLatest.  No event says so.
//
//////////////////////////////////////////////////////////////////////////
int64 CCircuitTestRun::GetCurvesEnd(int64 iLatest)
{
	CPortOutput*	pcCurve;
	int64			iEnd;
	size			i;
	size			j;

	iEnd = mpcSimulation->GetTime();
	for (i = 0; i < mapsDrivers.NumElements(); i++)
	{
		for (j = 0; j < mapsDrivers.GetPtr(i)->apcPins.NumElements(); j++)
		{
			pcCurve = mapsDrivers.GetPtr(i)->GetTrace(j, mpcSimulation)->GetWeakCurve();
			if (pcCurve->IsSlew() && (pcCurve->GetEndTime() > iEnd))
			{
				iEnd = pcCurve->GetEndTime();
			}
		}
	}
	return (iEnd < iLatest) ? iEnd : iLatest;
}


//////////////////////////////////////////////////////////////////////////
//
// Runs the phase on, taking what it runs from puiEvents.  True once it's
// over.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitTestRun::RunPhase(size* puiEvents)
{
	CTimeline*	pcTimeline;
	int64		iTime;
	int64		iEnd;
	bool		bAny;
	bool		bPast;

	if (mePhase == CTP_PoweringUp)
	{
		while ((*puiEvents > 0) && mpcSimulation->IsPoweringUp())
		{
			if (!mpcSimulation->RunSimultaneous())
			{
				return true;
			}
			(*puiEvents)--;
		}
		return !mpcSimulation->IsPoweringUp();
	}

	pcTimeline = mpcSimulation->GetTimeline();
	iTime = GetPhaseTime();
	iEnd = miPhaseStart + ((iTime > 0) ? iTime : NanosecondsToTime((int64)CIRCUIT_TEST_SETTLE_TIME));
	while (*puiEvents > 0)
	{
		bAny = pcTimeline->GetFirstSimultaneousEvents() != NULL;
		bPast = bAny && (pcTimeline->GetFirstSimultaneousEvents()->GetTime() > iEnd);
		if (!bAny || bPast)
		{
			iEnd = ((iTime > 0) || bPast) ? iEnd : GetCurvesEnd(iEnd);
			if (iEnd > pcTimeline->GetTime())
			{
				pcTimeline->RunToTime(iEnd - pcTimeline->GetTime());
			}
			mbSettled = !bPast && (iTime == 0);
			masResults.Get(muiRow)->bUnsettled |= bPast && (iTime == 0) && (mePhase != CTP_Settling);
			return true;
		}
		pcTimeline->RunSimultaneous();
		(*puiEvents)--;
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the first row has a time and drives nothing, as one that lets a
// program run.  It then begins as the circuit's reset ends, and the signals
// are watched from there.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitTestRun::IsLeftToRun(void)
{
	SCircuitTestCell	sCell;
	size				i;

	if (msTest.asRows.Get(0)->iTime == 0)
	{
		return false;
	}
	for (i = 0; i < mapsDrivers.NumElements(); i++)
	{
		ParseCell(0, i, &sCell);
		if ((sCell.eCell == CTC_Drive) || (sCell.eCell == CTC_Clock))
		{
			return false;
		}
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// On to the next: a row's pins, its clocks, the clocks back, and the look at
// the pins that ends it.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestRun::EndPhase(void)
{
	if ((muiRow == 0) && (mePhase == CTP_Driven) && !IsLeftToRun())
	{
		StartWatch();
	}
	if (mbSettled)
	{
		mcWatch.Settled();
	}
	switch (mePhase)
	{
	case CTP_PoweringUp:
		if (IsLeftToRun())
		{
			StartWatch();
			BeginRow();
			break;
		}
		mePhase = CTP_Settling;
		miPhaseStart = mpcSimulation->GetTime();
		break;
	case CTP_Settling:
		BeginRow();
		break;
	case CTP_Driven:
	case CTP_ClockChanged:
		if (HasClocks())
		{
			ChangeClocks();
			mePhase = (mePhase == CTP_Driven) ? CTP_ClockChanged : CTP_ClockBack;
			miPhaseStart = mpcSimulation->GetTime();
			break;
		}
		CheckRow();
		break;
	case CTP_ClockBack:
		CheckRow();
		break;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Lets go of what the row lets go of, and drives the rest.  A clock that
// hasn't been driven yet starts low.
//
//////////////////////////////////////////////////////////////////////////
//noinspection RepeatedExpression: each loop over the columns reads its cells, all they share.
void CCircuitTestRun::BeginRow(void)
{
	SCircuitTestCell	sCell;
	SCircuitTestDriver*	psDriver;
	size				uiChanged;
	size				i;

	uiChanged = 0;
	for (i = 0; i < mapsDrivers.NumElements(); i++)
	{
		psDriver = ParseCell(muiRow, i, &sCell);
		uiChanged += psDriver->IsChange(&sCell) ? 1 : 0;
	}
	mcWatch.Driven(uiChanged > 1);
	for (i = 0; i < mapsDrivers.NumElements(); i++)
	{
		psDriver = ParseCell(muiRow, i, &sCell);
		if (sCell.eCell == CTC_Drive)
		{
			psDriver->Drive(mpcSimulation->GetTimeline(), sCell.uiValue);
		}
		else if (sCell.eCell == CTC_Clock)
		{
			psDriver->Drive(mpcSimulation->GetTimeline(), psDriver->bDriving ? psDriver->uiValue : 0);
		}
		else if (sCell.eCell != CTC_Same)
		{
			psDriver->LetGo(mpcSimulation->GetTimeline());
		}
	}
	mePhase = CTP_Driven;
	miPhaseStart = mpcSimulation->GetTime();
	masResults.Get(muiRow)->iStarted = miPhaseStart;
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit's pins go out of it, so what floats there may be driven by what
// it's joined to, and the test's drivers are no part of it.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestRun::StartWatch(void)
{
	CArrayTemplatePtr<CPinView>	apcPins;
	CPin*						pcPin;
	size						i;
	size						j;

	for (i = 0; i < mapsDrivers.NumElements(); i++)
	{
		if (mapsDrivers.GetPtr(i)->pcConstant != NULL)
		{
			mcWatch.LeaveOut(mapsDrivers.GetPtr(i)->pcConstant);
		}
	}
	apcPins.Init();
	GetCircuitPinViews(mpcViewPath->GetCircuitView(), &apcPins);
	for (i = 0; i < apcPins.NumElements(); i++)
	{
		pcPin = (CPin*)apcPins.GetPtr(i)->GetComponent(mpcViewPath, mpcSimulation);
		for (j = 0; (pcPin != NULL) && (j < (size)apcPins.GetPtr(i)->GetBitWidth()); j++)
		{
			if (pcPin->GetTracePort(j)->GetTrace() != NULL)
			{
				mcWatch.LeaveOut(pcPin->GetTracePort(j)->GetTrace());
			}
		}
	}
	apcPins.Kill();
	mcWatch.Start(mpcSimulation->GetCircuit(), mpcSimulation->GetTimeline());
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestRun::ChangeClocks(void)
{
	SCircuitTestCell	sCell;
	SCircuitTestDriver*	psDriver;
	size				uiClocks;
	size				i;

	uiClocks = 0;
	for (i = 0; i < mapsDrivers.NumElements(); i++)
	{
		ParseCell(muiRow, i, &sCell);
		uiClocks += (sCell.eCell == CTC_Clock) ? 1 : 0;
	}
	mcWatch.Driven(uiClocks > 1);
	for (i = 0; i < mapsDrivers.NumElements(); i++)
	{
		psDriver = ParseCell(muiRow, i, &sCell);
		if (sCell.eCell == CTC_Clock)
		{
			psDriver->Drive(mpcSimulation->GetTimeline(), psDriver->uiValue ^ 1);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitTestRun::HasClocks(void)
{
	SCircuitTestCell	sCell;
	size				i;

	for (i = 0; i < mapsDrivers.NumElements(); i++)
	{
		ParseCell(muiRow, i, &sCell);
		if (sCell.eCell == CTC_Clock)
		{
			return true;
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// Looks at the pins, and begins the next row if it's wanted; otherwise the
// circuit is left as it is, and RunTo begins it.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestRun::CheckRow(void)
{
	SCircuitTestRowResult*	psResult;
	size					i;

	psResult = masResults.Get(muiRow);
	psResult->eResult = psResult->bUnsettled ? CTRS_Failed : CTRS_Passed;
	for (i = 0; i < mapsDrivers.NumElements(); i++)
	{
		CheckColumn(i);
		if (psResult->asReads.Get(i)->bWrong)
		{
			psResult->eResult = CTRS_Failed;
		}
	}
	muiRow++;
	mePhase = CTP_Driven;
	miPhaseStart = -1;
	if (IsRunning())
	{
		BeginRow();
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestRun::CheckColumn(size uiColumn)
{
	SCircuitTestCell	sCell;
	SCircuitTestDriver*	psDriver;
	SCircuitTestRead*	psRead;
	STraceValue			asValues[RADIX_MAX_BIT_WIDTH];
	size				uiPins;
	size				i;

	ParseCell(muiRow, uiColumn, &sCell);
	if ((sCell.eCell != CTC_Expect) && (sCell.eCell != CTC_Floating))
	{
		return;
	}

	psDriver = mapsDrivers.GetPtr(uiColumn);
	psRead = masResults.Get(muiRow)->asReads.Get(uiColumn);
	uiPins = psDriver->NumBits();
	psDriver->Read(mpcSimulation, asValues);
	if ((sCell.eCell == CTC_Floating) && psDriver->IsFloating(mpcSimulation))
	{
		psRead->szRead.Set("Z");
		return;
	}
	AppendTraceValues(&psRead->szRead, asValues, (int)uiPins, (uiPins == 1) ? RADIX_Binary : RADIX_Hexadecimal, 0);
	psRead->szRead.Replace('X', '?');
	psRead->szRead.Replace('.', 'Z');
	psRead->bWrong = sCell.eCell == CTC_Floating;
	for (i = 0; i < uiPins; i++)
	{
		if ((((sCell.uiCare >> i) & 1) != 0) && (asValues[i].eValue != ((((sCell.uiValue >> i) & 1) != 0) ? TV_High : TV_Low)))
		{
			psRead->bWrong = true;
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The cells have all been read once, so none is wrong.
//
//////////////////////////////////////////////////////////////////////////
SCircuitTestDriver* CCircuitTestRun::ParseCell(size uiRow, size uiColumn, SCircuitTestCell* psCell)
{
	SCircuitTestDriver*	psDriver;
	CChars				szError;

	szError.Init();
	psDriver = mapsDrivers.GetPtr(uiColumn);
	psCell->Parse(msTest.asRows.Get(uiRow)->aszCells.GetText(uiColumn), psDriver->NumBits(), &szError);
	szError.Kill();
	return psDriver;
}


//////////////////////////////////////////////////////////////////////////
//
// What is wrong with a row that failed: "D0..D7 is 3F and should be 3E,
// ~{INT} is 1 and should be L".
//
//////////////////////////////////////////////////////////////////////////
void CCircuitTestRun::AppendWrong(CChars* pszDest, size uiRow)
{
	SCircuitTestRowResult*	psResult;
	const char*				szCell;
	const char*				szBetween;
	size					i;

	psResult = masResults.Get(uiRow);
	szBetween = "";
	if (psResult->bUnsettled)
	{
		pszDest->Append("it hadn't settled, and has no time of its own");
		szBetween = ", ";
	}
	for (i = 0; i < psResult->asReads.NumElements(); i++)
	{
		if (psResult->asReads.Get(i)->bWrong)
		{
			szCell = msTest.asRows.Get(uiRow)->aszCells.GetText(i);
			pszDest->AppendList(szBetween, msTest.asColumns.Get(i)->szPins.Text(), " is ", psResult->asReads.Get(i)->szRead.Text(), " and should be ", (szCell[0] == '=') ? &szCell[1] : szCell, NULL);
			szBetween = ", ";
		}
	}
}

