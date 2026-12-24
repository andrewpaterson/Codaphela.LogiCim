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
#include "BaseLib/PointerFunctions.h"
#include "BaseLib/StringHelper.h"
#include "MicroprocessorLib/CircuitComponent.h"
#include "MicroprocessorLib/LongTime.h"
#include "MicroprocessorLib/PortHolder.h"
#include "CircuitView.h"
#include "IntegratedCircuitView.h"
#include "ProjectFile.h"
#include "ViewPath.h"
#include "CircuitTestRun.h"
#include "FaultMarks.h"
#include "CircuitSignalFaults.h"


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitSignalPin::Init(void)
{
	szPlace.Init();
	szPart.Init();
	szSymbol.Init();
	szPin.Init();
	szPort.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitSignalPin::Kill(void)
{
	szPort.Kill();
	szPin.Kill();
	szSymbol.Kill();
	szPart.Kill();
	szPlace.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// It's initialised already.
//
//////////////////////////////////////////////////////////////////////////
void SCircuitSignalPin::Copy(SCircuitSignalPin* psPin)
{
	szPlace.Set(psPin->szPlace.Text());
	szPart.Set(psPin->szPart.Text());
	szSymbol.Set(psPin->szSymbol.Text());
	szPin.Set(psPin->szPin.Text());
	szPort.Set(psPin->szPort.Text());
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool SCircuitSignalPin::IsSamePart(SCircuitSignalPin* psPin)
{
	return szPlace.Equals(psPin->szPlace) && szPart.Equals(psPin->szPart) && szSymbol.Equals(psPin->szSymbol);
}


//////////////////////////////////////////////////////////////////////////
//
// By place, the board tested first, then part, then pin, numbers in them in
// order: "IC2" before "IC10".
//
//////////////////////////////////////////////////////////////////////////
int SCircuitSignalPin::Compare(SCircuitSignalPin* psPin)
{
	int	iResult;

	iResult = CompareNumberedNames(szPlace.Text(), psPin->szPlace.Text());
	iResult = (iResult != 0) ? iResult : CompareNumberedNames(szPart.Text(), psPin->szPart.Text());
	iResult = (iResult != 0) ? iResult : CompareNumberedNames(szPin.Text(), psPin->szPin.Text());
	return (iResult != 0) ? iResult : CompareNumberedNames(szPort.Text(), psPin->szPort.Text());
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitSignalFault::Init(ECircuitSignalFault eTheFault, const char* szTheSchematic)
{
	eFault = eTheFault;
	szSchematic.Init(szTheSchematic);
	sPin.Init();
	sOther.Init();
	fOhms = 0.0f;
	aszPins.Init();
	szPart.Init();
	iLongest = 0;
	iNeeded = 0;
	bRising = false;
	bAssumed = false;
	szTest.Init();
	uiRow = 0;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitSignalFault::Kill(void)
{
	szTest.Kill();
	szPart.Kill();
	aszPins.Kill();
	sOther.Kill();
	sPin.Kill();
	szSchematic.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool SCircuitSignalFault::IsTiming(void) const { return (eFault >= CSF_Setup) && (eFault <= CSF_Pulse); }


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitSignalChip::Init(const char* szTheSchematic, const char* szThePart)
{
	szSchematic.Init(szTheSchematic);
	szPart.Init(szThePart);
	bSwitched = false;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SCircuitSignalChip::Kill(void)
{
	szPart.Kill();
	szSchematic.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Whether they are one fault, of the same chips.
//
//////////////////////////////////////////////////////////////////////////
bool SCircuitSignalFault::IsSame(SCircuitSignalFault* psFault)
{
	if ((eFault != psFault->eFault) || !szSchematic.Equals(psFault->szSchematic) || !sPin.IsSamePart(&psFault->sPin))
	{
		return false;
	}
	if ((eFault == CSF_NotReset) || (eFault == CSF_PowerUpData))
	{
		return true;
	}
	if (!sOther.IsSamePart(&psFault->sOther))
	{
		return false;
	}
	if (!IsTiming())
	{
		return true;
	}
	return sOther.szPort.Equals(psFault->sOther.szPort) && (bRising == psFault->bRising) && ((iNeeded == psFault->iNeeded) || (eFault == CSF_Steady)) && ((eFault != CSF_Pulse) || sPin.szPort.Equals(psFault->sPin.szPort));
}


//////////////////////////////////////////////////////////////////////////
//
// The view that made the component, in the circuit of the path or one below
// it, and the names of the instances down to it, into psPin.  False if none
// did, as a supply that a view was given.
//
//////////////////////////////////////////////////////////////////////////
static bool FindSignalPart(CViewPath* pcPath, CCircuitSimulation* pcSimulation, CCircuitComponent* pcComponent, const char* szPort, SCircuitSignalPin* psPin)
{
	CCircuitView*	pcCircuit;
	CComponentView*	pcView;
	CViewPath*		pcChild;
	CChars			szPlace;
	size			i;

	pcCircuit = pcPath->GetCircuitView();
	for (i = 0; i < pcCircuit->NumComponents(); i++)
	{
		pcView = pcCircuit->GetComponent(i);
		if (pcView->GetComponent(pcPath, pcSimulation) == pcComponent)
		{
			psPin->szPart.Set(pcView->GetName());
			psPin->szSymbol.Set(pcView->GetSchematicSymbol());
			psPin->szPort.Set(szPort);
			pcView->GetSchematicPin(szPort, &psPin->szPin);
			return true;
		}
		pcChild = (pcView->GetCircuitInstanceView() != NULL) ? pcPath->FindChild(pcView->GetCircuitInstanceView()) : NULL;
		if ((pcChild != NULL) && FindSignalPart(pcChild, pcSimulation, pcComponent, szPort, psPin))
		{
			szPlace.Init(pcView->GetName());
			szPlace.AppendList(psPin->szPlace.Empty() ? "" : "/", psPin->szPlace.Text(), NULL);
			psPin->szPlace.Set(szPlace.Text());
			szPlace.Kill();
			return true;
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static float32 GetSeriesResistance(CPort* pcPort) { return pcPort->IsLogicPort() ? ((CLogicPort*)pcPort)->GetSeriesResistance() : 0.0f; }


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitSignalFaults::Init(void)
{
	mapsFaults.Init();
	mapsUnchecked.Init();
	mcChips.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
//noinspection NearDuplicate, DuplicatedCode: SafeKill of each of an array of pointers, which needs their type.
static void KillSignalFaults(CArrayTemplatePtr<SCircuitSignalFault>* papsFaults)
{
	SCircuitSignalFault*	psFault;
	size					i;

	for (i = 0; i < papsFaults->NumElements(); i++)
	{
		psFault = papsFaults->GetPtr(i);
		SafeKill(psFault);
	}
	papsFaults->Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitSignalFaults::Kill(void)
{
	size	i;

	for (i = 0; i < mcChips.NumElements(); i++)
	{
		mcChips.GetValue(i)->Kill();
	}
	mcChips.Kill();
	KillSignalFaults(&mapsUnchecked);
	KillSignalFaults(&mapsFaults);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static bool HasOutput(CIntegratedCircuit* pcChip)
{
	EPortType	eType;
	size		i;

	for (i = 0; i < pcChip->NumPorts(); i++)
	{
		eType = pcChip->GetPort(i)->GetPortType();
		if (pcChip->GetPort(i)->IsLogicPort() && ((eType == PT_Output) || (eType == PT_Bidirectional)))
		{
			return true;
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// What the test, which has run, found its circuit's signals do.  The circuit
// was converted from szSchematic, or is the LogiCim file szSchematic's own.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitSignalFaults::Add(CCircuitTestRun* pcRun, const char* szSchematic)
{
	CSignalWatch*			pcWatch;
	SSignalFight*			psFight;
	SSignalFloat*			psFloat;
	SCircuitSignalFault		sFault;
	int64					iShortest;
	size					i;

	pcWatch = pcRun->GetSignalWatch();
	pcWatch->Stop();
	iShortest = NanosecondsToTime((int64)CIRCUIT_SIGNAL_SHORTEST_FIGHT);
	for (i = 0; i < pcWatch->NumFights(); i++)
	{
		psFight = pcWatch->GetFight(i);
		if ((psFight->iLongest >= iShortest) || (psFight->iLongestAssumed >= iShortest))
		{
			sFault.Init(CSF_Fight, szSchematic);
			sFault.bAssumed = psFight->iLongest < iShortest;
			sFault.fOhms = GetSeriesResistance(psFight->pcPort) + GetSeriesResistance(psFight->pcOther);
			sFault.iLongest = sFault.bAssumed ? psFight->iLongestAssumed : psFight->iLongest;
			Add(&mapsFaults, pcRun, &sFault, psFight->pcPort, psFight->pcOther, sFault.bAssumed ? psFight->iLongestAssumedAt : psFight->iLongestAt);
			sFault.Kill();
		}
	}
	for (i = 0; i < pcWatch->NumFloats(); i++)
	{
		psFloat = pcWatch->GetFloat(i);
		sFault.Init((psFloat->pcClock != NULL) ? CSF_FloatingTaken : CSF_Floating, szSchematic);
		sFault.iLongest = psFloat->iLongest;
		Add(&mapsFaults, pcRun, &sFault, psFloat->pcPort, psFloat->pcClock, psFloat->iAt);
		sFault.Kill();
	}
	AddTimings(pcRun, szSchematic);
	AddChips(pcRun, pcRun->GetViewPath());
}


//////////////////////////////////////////////////////////////////////////
//
// The chips of the path's circuit and those below it, of the circuits that
// were converted from a schematic.  One with no output isn't one, nor is a bus
// switch or a resistor: what they pass on is another chip's.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitSignalFaults::AddChips(CCircuitTestRun* pcRun, CViewPath* pcPath)
{
	SCircuitSource*			psSource;
	CCircuitView*			pcCircuit;
	CComponentView*			pcView;
	CIntegratedCircuit*		pcChip;
	CViewPath*				pcChild;
	size					i;

	pcCircuit = pcPath->GetCircuitView();
	psSource = &pcCircuit->GetFile()->sSource;
	for (i = 0; i < pcCircuit->NumComponents(); i++)
	{
		pcView = pcCircuit->GetComponent(i);
		pcChild = (pcView->GetCircuitInstanceView() != NULL) ? pcPath->FindChild(pcView->GetCircuitInstanceView()) : NULL;
		if (pcChild != NULL)
		{
			AddChips(pcRun, pcChild);
		}
		//noinspection HelperBypassed: IsSamePath is of files' paths
		if (psSource->IsEmpty() || (pcView->GetIntegratedCircuitView() == NULL) || (StringCompare(pcView->GetXMLName(), "Pin") == 0))
		{
			continue;
		}
		pcChip = pcView->GetIntegratedCircuitView()->GetIntegratedCircuit(pcPath, pcRun->GetSimulation());
		if ((pcChip != NULL) && pcChip->NeedsPower() && !pcChip->IsSwitch() && HasOutput(pcChip))
		{
			AddChip(psSource->szSchematic.Text(), pcView->GetName(), pcRun->GetSignalWatch()->HasSwitched(pcChip));
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A chip of the schematic, at one of the places it is in one of the tests.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitSignalFaults::AddChip(const char* szSchematic, const char* szPart, bool bSwitched)
{
	SCircuitSignalChip*	psChip;
	CChars				szKey;
	bool				bAdded;

	szKey.Init(szSchematic);
	szKey.AppendList("|", szPart, NULL);
	psChip = mcChips.FindOrAdd(szKey.Text(), szKey.Length(), &bAdded);
	szKey.Kill();
	if (bAdded)
	{
		psChip->Init(szSchematic, szPart);
	}
	psChip->bSwitched |= bSwitched;
}


//////////////////////////////////////////////////////////////////////////
//
// Those too close together, and what couldn't be told.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitSignalFaults::AddTimings(CCircuitTestRun* pcRun, const char* szSchematic)
{
	static const ECircuitSignalFault	aeFaults[] = { CSF_Setup, CSF_Hold, CSF_Steady, CSF_Pulse };
	CSignalWatch*			pcWatch;
	SSignalTiming*			psTiming;
	SCircuitSignalFault		sFault;
	size					i;

	pcWatch = pcRun->GetSignalWatch();
	for (i = 0; i < pcWatch->NumTimings(); i++)
	{
		psTiming = pcWatch->GetTiming(i);
		sFault.Init(aeFaults[psTiming->eTiming], szSchematic);
		sFault.iNeeded = psTiming->iNeeded;
		sFault.iLongest = psTiming->iNeeded - psTiming->iHad;
		sFault.bRising = psTiming->bRising;
		Add(psTiming->bSkewed ? &mapsUnchecked : &mapsFaults, pcRun, &sFault, psTiming->pcPort, psTiming->pcClock, psTiming->iAt);
		sFault.Kill();
	}
	for (i = 0; i < pcWatch->NumUntimed(); i++)
	{
		sFault.Init(CSF_NoTimes, szSchematic);
		sFault.szPart.Set(pcWatch->GetUntimed(i)->GetPartNumber());
		Add(&mapsUnchecked, pcRun, &sFault, pcWatch->GetUntimed(i)->GetPort((size)0), NULL, 0);
		sFault.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A chip's output that is still as it powered up after the reset that ends in
// the row the test has run to, and the control of another chip that it
// reaches, NULL if none.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitSignalFaults::AddPowerUp(CCircuitTestRun* pcRun, const char* szSchematic, CPort* pcPort, CPort* pcControl, bool bFault)
{
	SCircuitSignalFault	sFault;

	sFault.Init(bFault ? CSF_NotReset : CSF_PowerUpData, szSchematic);
	Add(bFault ? &mapsFaults : &mapsUnchecked, pcRun, &sFault, pcPort, pcControl, pcRun->GetSimulation()->GetTime());
	sFault.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The fault, of pcPort and pcOther, which can be NULL, that began at iAt.  Of
// two chips that fight the first (SCircuitSignalPin::Compare) has the fault.
// It's one with any other of the same chips, whose pin is then the lower
// numbered, and whose time the longer, a sure one before one assumed.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitSignalFaults::Add(CArrayTemplatePtr<SCircuitSignalFault>* papsFaults, CCircuitTestRun* pcRun, SCircuitSignalFault* psFault, CPort* pcPort, CPort* pcOther, int64 iAt)
{
	SCircuitSignalFault*	psBefore;
	SCircuitSignalPin		sPin;
	bool					bOther;
	bool					bLonger;
	size					i;

	FindSignalPart(pcRun->GetViewPath(), pcRun->GetSimulation(), pcPort->GetHolder()->GetComponent(), pcPort->GetName(), &psFault->sPin);
	bOther = (pcOther != NULL) && FindSignalPart(pcRun->GetViewPath(), pcRun->GetSimulation(), pcOther->GetHolder()->GetComponent(), pcOther->GetName(), &psFault->sOther);
	if ((psFault->eFault == CSF_Fight) && bOther && !psFault->sOther.szPin.Empty() && (psFault->sPin.szPin.Empty() || (psFault->sPin.Compare(&psFault->sOther) > 0)))
	{
		sPin = psFault->sPin;
		psFault->sPin = psFault->sOther;
		psFault->sOther = sPin;
	}

	psBefore = NULL;
	for (i = 0; (i < papsFaults->NumElements()) && (psBefore == NULL); i++)
	{
		psBefore = papsFaults->GetPtr(i);
		psBefore = psBefore->IsSame(psFault) ? psBefore : NULL;
	}
	if (psBefore == NULL)
	{
		psBefore = NewMalloc<SCircuitSignalFault>();
		psBefore->Init(psFault->eFault, psFault->szSchematic.Text());
		psBefore->sPin.Copy(&psFault->sPin);
		psBefore->sOther.Copy(&psFault->sOther);
		psBefore->fOhms = psFault->fOhms;
		psBefore->szPart.Set(psFault->szPart.Text());
		psBefore->bRising = psFault->bRising;
		psBefore->bAssumed = true;
		psBefore->iLongest = -1;
		papsFaults->Add(psBefore);
	}
	else if (psFault->sPin.Compare(&psBefore->sPin) < 0)
	{
		psBefore->sPin.Copy(&psFault->sPin);
		psBefore->sOther.Copy(&psFault->sOther);
	}
	if (!psBefore->aszPins.Contains(psFault->sPin.szPort.Text()))
	{
		psBefore->aszPins.Add(psFault->sPin.szPort.Text());
	}
	bLonger = (psFault->bAssumed == psBefore->bAssumed) ? (psFault->iLongest > psBefore->iLongest) : psBefore->bAssumed;
	if (bLonger)
	{
		psBefore->bAssumed = psFault->bAssumed;
		psBefore->iLongest = psFault->iLongest;
		psBefore->iNeeded = psFault->iNeeded;
		psBefore->szTest.Set(pcRun->GetTest()->szName.Text());
		psBefore->uiRow = pcRun->GetRowAt(iAt);
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
size CCircuitSignalFaults::NumFaults(void) const { return mapsFaults.NumElements(); }
SCircuitSignalFault* CCircuitSignalFaults::GetFault(size uiIndex) { return mapsFaults.GetPtr(uiIndex); }
size CCircuitSignalFaults::NumUnchecked(void) const { return mapsUnchecked.NumElements(); }
SCircuitSignalFault* CCircuitSignalFaults::GetUnchecked(size uiIndex) { return mapsUnchecked.GetPtr(uiIndex); }
size CCircuitSignalFaults::NumChips(void) const { return mcChips.NumElements(); }
SCircuitSignalChip* CCircuitSignalFaults::GetChip(size uiIndex) { return mcChips.GetValue(uiIndex); }

