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
#include "MicroprocessorLib/ChipInputs.h"
#include "MicroprocessorLib/IntegratedCircuit.h"
#include "CircuitEditor.h"
#include "CircuitSignalFaults.h"
#include "CircuitTestRun.h"
#include "CircuitPowerUps.h"


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitPowerUps::Init(void)
{
	masPins.Init();
	mapcPorts.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CCircuitPowerUps::Kill(void)
{
	mapcPorts.Kill();
	masPins.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The row in which the reset ends for a column with these cells, false if it
// never does.
//
//////////////////////////////////////////////////////////////////////////
static bool FindColumnResetEnd(SCircuitTest* psTest, size uiColumn, CCircuitView* pcCircuit, size* puiRow)
{
	SCircuitTestCell	sCell;
	CChars				szError;
	const char*			szPins;
	uint64				uiInactive;
	size				uiWidth;
	bool				bActive;
	size				i;

	szPins = psTest->asColumns.Get(uiColumn)->szPins.Text();
	uiWidth = GetCircuitTestWidth(pcCircuit, szPins);
	uiInactive = (szPins[0] == '~') ? (MAX_UINT64 >> (64 - uiWidth)) : 0;
	bActive = false;
	for (i = 0; i < psTest->asRows.NumElements(); i++)
	{
		szError.Init();
		sCell.Parse(psTest->asRows.Get(i)->aszCells.GetText(uiColumn), uiWidth, &szError);
		szError.Kill();
		if (((sCell.eCell == CTC_Clock) && !bActive) || ((sCell.eCell == CTC_Drive) && bActive && (sCell.uiValue == uiInactive)))
		{
			*puiRow = i;
			return true;
		}
		bActive = (sCell.eCell == CTC_Drive) ? (sCell.uiValue != uiInactive) : bActive;
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// The row in which the test's first reset ends, the last of them if it has
// several.  False if it has none.
//
//////////////////////////////////////////////////////////////////////////
bool CCircuitPowerUps::FindResetEnd(SCircuitTest* psTest, CCircuitView* pcCircuit, size* puiRow)
{
	size	uiRow;
	bool	bFound;
	size	i;

	bFound = false;
	*puiRow = 0;
	for (i = 0; i < psTest->asColumns.NumElements(); i++)
	{
		if (psTest->asColumns.Get(i)->szPins.ContainsIgnoreCase("Reset") && FindColumnResetEnd(psTest, i, pcCircuit, &uiRow))
		{
			*puiRow = (!bFound || (uiRow > *puiRow)) ? uiRow : *puiRow;
			bFound = true;
		}
	}
	return bFound;
}


//////////////////////////////////////////////////////////////////////////
//
// Runs the test, one of the file's own, from each starting state.  The
// project's own power-up state is as it was afterwards.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitPowerUps::Check(CCircuitEditor* pcEditor, SProjectFile* psFile, SCircuitTest* psTest, CCircuitSignalFaults* pcFaults)
{
	CCircuitViews*	pcCircuits;
	CCircuitView*	pcCircuit;
	EPowerUpState	eState;
	uint32			uiSeed;
	size			uiRow;
	size			i;

	pcCircuits = pcEditor->GetCircuits();
	pcCircuit = pcCircuits->Get(psFile, psTest->szCircuit.Text());
	if ((pcCircuit == NULL) || !FindResetEnd(psTest, pcCircuit, &uiRow))
	{
		return;
	}
	eState = pcCircuits->GetPowerUpState();
	uiSeed = pcCircuits->GetPowerUpSeed();
	for (i = 0; i < CIRCUIT_POWER_UP_STATES * 2; i++)
	{
		pcCircuits->SetPowerUp(((i % 2) == 0) ? PUS_Random : PUS_RandomInverted, (uint32)(i / 2) + 1);
		if (!pcEditor->StartTest(psFile, psTest->szName.Text()))
		{
			break;
		}
		Run(pcEditor->GetTestRun(), uiRow, i == 0);
		if (i + 1 == CIRCUIT_POWER_UP_STATES * 2)
		{
			AddFaults(pcEditor->GetTestRun(), psFile->sSource.szSchematic.Text(), pcFaults);
		}
		pcEditor->EndTest();
	}
	pcCircuits->SetPowerUp(eState, uiSeed);
}


//////////////////////////////////////////////////////////////////////////
//
// The pins of the run's circuit's chips, the test's drivers' among them.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitPowerUps::GetPorts(CCircuitTestRun* pcRun)
{
	CCircuit*			pcCircuit;
	CIntegratedCircuit*	pcChip;
	size				i;
	size				j;

	mapcPorts.Kill();
	mapcPorts.Init();
	pcCircuit = pcRun->GetSimulation()->GetCircuit();
	for (i = 0; i < pcCircuit->NumIntegratedCircuits(); i++)
	{
		pcChip = pcCircuit->GetIntegratedCircuit(i);
		for (j = 0; j < pcChip->NumPorts(); j++)
		{
			if (pcChip->GetPort(j)->IsLogicPort())
			{
				mapcPorts.Add((CLogicPort*)pcChip->GetPort(j));
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Runs the test to the end of the row and sets each of masPins by how it is
// then.  What changes in the second half of a row that has a time is running;
// one without has settled.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitPowerUps::Run(CCircuitTestRun* pcRun, size uiRow, bool bFirst)
{
	CArrayTemplate<EPortWritten>	aeBefore;
	EPortWritten					eWritten;
	int64							iHalf;
	bool							bLooked;
	bool							bGoing;
	size							i;

	GetPorts(pcRun);
	if (bFirst)
	{
		masPins.Resize(mapcPorts.NumElements());
		masPins.Zero();
	}
	aeBefore.Init();
	aeBefore.Resize(mapcPorts.NumElements());
	pcRun->RunTo(uiRow);
	while (pcRun->Step(MAX_SIZE))
	{
	}
	pcRun->RunTo(uiRow + 1);
	iHalf = pcRun->GetTest()->asRows.Get(uiRow)->iTime / 2;
	bLooked = false;
	do
	{
		bGoing = pcRun->Step((iHalf > 0) ? CIRCUIT_POWER_UP_EVENTS : MAX_SIZE);
		if ((iHalf > 0) && (pcRun->GetSimulation()->GetTime() < pcRun->GetResult(uiRow)->iStarted + iHalf))
		{
			continue;
		}
		for (i = 0; i < mapcPorts.NumElements(); i++)
		{
			eWritten = mapcPorts.GetPtr(i)->GetWritten();
			masPins.Get(i)->bRunning |= bLooked && (eWritten != *aeBefore.Get(i));
			*aeBefore.Get(i) = eWritten;
		}
		bLooked = true;
	}
	while (bGoing);

	for (i = 0; i < mapcPorts.NumElements(); i++)
	{
		if (bFirst)
		{
			masPins.Get(i)->eWritten = *aeBefore.Get(i);
		}
		masPins.Get(i)->bDiffers |= masPins.Get(i)->eWritten != *aeBefore.Get(i);
	}
	aeBefore.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The outputs that differ, of the chips that remember.  One on a trace of its
// own goes nowhere, so it doesn't count.
//
//////////////////////////////////////////////////////////////////////////
void CCircuitPowerUps::AddFaults(CCircuitTestRun* pcRun, const char* szSchematic, CCircuitSignalFaults* pcFaults)
{
	CIntegratedCircuit*	pcChip;
	CLogicPort*			pcPort;
	CLogicPort*			pcControl;
	size				uiOutputs;
	size				i;
	size				j;

	for (i = 0; i < mapcPorts.NumElements(); i++)
	{
		pcPort = mapcPorts.GetPtr(i);
		pcChip = (CIntegratedCircuit*)pcPort->GetHolder()->GetComponent();
		if (!masPins.Get(i)->bDiffers || masPins.Get(i)->bRunning || (pcChip->GetStateXMLName() == NULL) || (pcPort->GetTrace() == NULL) || (pcPort->GetTrace()->NumConnectedPorts() < 2))
		{
			continue;
		}
		uiOutputs = 0;
		for (j = 0; j < pcChip->NumPorts(); j++)
		{
			uiOutputs += (pcChip->GetPort(j)->GetPortType() != PT_Input) && pcChip->GetPort(j)->IsLogicPort();
		}
		pcControl = FindControl(pcPort);
		pcFaults->AddPowerUp(pcRun, szSchematic, pcPort, pcControl, (pcControl != NULL) || (uiOutputs <= CIRCUIT_POWER_UP_FLIP_FLOP_PINS));
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The first clock, enable or reset that changes with the output, NULL if none
// does.
//
//////////////////////////////////////////////////////////////////////////
CLogicPort* CCircuitPowerUps::FindControl(CLogicPort* pcOutput)
{
	size	i;

	for (i = 0; i < masPins.NumElements(); i++)
	{
		masPins.Get(i)->bFollowed = false;
	}
	masPins.Get(mapcPorts.Find(pcOutput))->bFollowed = true;
	return FindControlOn(pcOutput->GetTrace());
}


//////////////////////////////////////////////////////////////////////////
//
// One on the trace, or on what a chip there drives from it.
//
//////////////////////////////////////////////////////////////////////////
CLogicPort* CCircuitPowerUps::FindControlOn(CTrace* pcTrace)
{
	CChipInputs			cInputs;
	CIntegratedCircuit*	pcChip;
	CLogicPort*			pcControl;
	size				uiPort;
	size				i;
	size				j;

	pcControl = NULL;
	for (i = 0; (i < pcTrace->NumConnectedPorts()) && (pcControl == NULL); i++)
	{
		uiPort = mapcPorts.Find((CLogicPort*)pcTrace->GetConnectedPort(i));
		if ((uiPort == ARRAY_ELEMENT_NOT_FOUND) || (mapcPorts.GetPtr(uiPort)->GetPortType() == PT_Output))
		{
			continue;
		}
		pcChip = (CIntegratedCircuit*)mapcPorts.GetPtr(uiPort)->GetHolder()->GetComponent();
		cInputs.Init();
		pcChip->GetChipInputs(&cInputs);
		for (j = 0; (j < cInputs.NumControls()) && (pcControl == NULL); j++)
		{
			pcControl = (cInputs.GetControl(j) == mapcPorts.GetPtr(uiPort)) ? cInputs.GetControl(j) : NULL;
		}
		cInputs.Kill();
		if ((pcControl == NULL) && (pcChip->GetStateXMLName() == NULL))
		{
			pcControl = FindControlThrough(pcChip);
		}
	}
	return pcControl;
}


//////////////////////////////////////////////////////////////////////////
//
// One on what the chip, which remembers nothing, drives that differs too.
//
//////////////////////////////////////////////////////////////////////////
CLogicPort* CCircuitPowerUps::FindControlThrough(CIntegratedCircuit* pcChip)
{
	CLogicPort*		pcControl;
	SPowerUpPin*	psPin;
	size			i;

	pcControl = NULL;
	for (i = 0; (i < mapcPorts.NumElements()) && (pcControl == NULL); i++)
	{
		psPin = masPins.Get(i);
		if ((mapcPorts.GetPtr(i)->GetHolder()->GetComponent() == pcChip) && psPin->bDiffers && !psPin->bRunning && !psPin->bFollowed && (mapcPorts.GetPtr(i)->GetTrace() != NULL))
		{
			psPin->bFollowed = true;
			pcControl = FindControlOn(mapcPorts.GetPtr(i)->GetTrace());
		}
	}
	return pcControl;
}

