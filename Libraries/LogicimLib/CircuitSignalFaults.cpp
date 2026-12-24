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
	iLongest = 0;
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
	aszPins.Kill();
	sOther.Kill();
	sPin.Kill();
	szSchematic.Kill();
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
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitSignalFaults::Kill(void)
{
	SCircuitSignalFault*	psFault;
	size					i;

	for (i = 0; i < mapsFaults.NumElements(); i++)
	{
		psFault = mapsFaults.GetPtr(i);
		SafeKill(psFault);
	}
	mapsFaults.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// What the test, which has run, found its circuit's signals do.  The circuit
// was converted from szSchematic, empty if it wasn't.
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
			Add(pcRun, &sFault, psFight->pcPort, psFight->pcOther, sFault.bAssumed ? psFight->iLongestAssumedAt : psFight->iLongestAt);
			sFault.Kill();
		}
	}
	for (i = 0; i < pcWatch->NumFloats(); i++)
	{
		psFloat = pcWatch->GetFloat(i);
		sFault.Init((psFloat->pcClock != NULL) ? CSF_FloatingTaken : CSF_Floating, szSchematic);
		sFault.iLongest = psFloat->iLongest;
		Add(pcRun, &sFault, psFloat->pcPort, psFloat->pcClock, psFloat->iAt);
		sFault.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The fault, of pcPort and pcOther, which can be NULL, that began at iAt.  Of
// two chips that fight the first (SCircuitSignalPin::Compare) has the fault.
// It's one with any other of the same chips, whose pin is then the lower
// numbered, and whose time the longer, a sure one before one assumed.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitSignalFaults::Add(CCircuitTestRun* pcRun, SCircuitSignalFault* psFault, CPort* pcPort, CPort* pcOther, int64 iAt)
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
	for (i = 0; (i < mapsFaults.NumElements()) && (psBefore == NULL); i++)
	{
		psBefore = mapsFaults.GetPtr(i);
		if ((psBefore->eFault != psFault->eFault) || !psBefore->szSchematic.Equals(psFault->szSchematic) || !psBefore->sPin.IsSamePart(&psFault->sPin) || !psBefore->sOther.IsSamePart(&psFault->sOther))
		{
			psBefore = NULL;
		}
	}
	if (psBefore == NULL)
	{
		psBefore = NewMalloc<SCircuitSignalFault>();
		psBefore->Init(psFault->eFault, psFault->szSchematic.Text());
		psBefore->sPin.Copy(&psFault->sPin);
		psBefore->sOther.Copy(&psFault->sOther);
		psBefore->fOhms = psFault->fOhms;
		psBefore->bAssumed = true;
		psBefore->iLongest = -1;
		mapsFaults.Add(psBefore);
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

