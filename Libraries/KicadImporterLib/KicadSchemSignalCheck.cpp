/** ---------------- COPYRIGHT NOTICE, DISCLAIMER, and LICENSE ------------- **

Copyright (c) 2026 Andrew Paterson

This file is part of The Codaphela Project: Codaphela KicadImporterLib

Codaphela KicadImporterLib is free software: you can redistribute it and/or modify
it under the terms of the GNU Lesser General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Codaphela KicadImporterLib is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU Lesser General Public License for more details.

You should have received a copy of the GNU Lesser General Public License
along with Codaphela KicadImporterLib.  If not, see <http://www.gnu.org/licenses/>.

** ------------------------------------------------------------------------ **/
#include "BaseLib/StringHelper.h"
#include "MicroprocessorLib/LongTime.h"
#include "MicroprocessorLib/SignalWatch.h"
#include "LogicimLib/ProjectFile.h"
#include "KicadSchemBoardFiles.h"
#include "KicadSchemSignalCheck.h"


//////////////////////////////////////////////////////////////////////////
//
// The design's pin that the circuit's was converted from.  NULL if there's
// none, as the schematic was changed or the part drawn in LogiCim.
//
//////////////////////////////////////////////////////////////////////////
static SKicadSchemDesignPin* FindKicadSchemSignalPin(CKicadSchemDesign* pcDesign, SCircuitSignalPin* psSignal)
{
	SKicadSchemDesignPin*	psPin;
	size					i;
	size					j;

	for (i = 0; (i < pcDesign->NumNets()) && !psSignal->szPin.Empty(); i++)
	{
		for (j = 0; j < pcDesign->GetNet(i)->uiNumPins; j++)
		{
			psPin = pcDesign->GetNetPin(i, j);
			if (psSignal->szPin.Equals(psPin->pcPin->GetNumber()) && psSignal->szSymbol.Equals(psPin->pcSymbol->GetUuid()) && psSignal->szPlace.Equals(pcDesign->GetPlace(psPin->uiPlace)->szPath))
			{
				return psPin;
			}
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The part and its pin: "B3/IC5's 1Q0".
//
//////////////////////////////////////////////////////////////////////////
static void AppendKicadSchemSignalPin(SCircuitSignalPin* psSignal, SKicadSchemDesignPin* psPin, CChars* pszText)
{
	pszText->AppendList(psSignal->szPlace.Text(), psSignal->szPlace.Empty() ? "" : "/", psSignal->szPart.Text(), "'s ", (psPin != NULL) ? psPin->pcPin->GetName() : psSignal->szPort.Text(), NULL);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void AppendKicadSchemSignalTime(SCircuitSignalFault* psSignal, CChars* pszText)
{
	if (psSignal->iLongest == SIGNAL_LASTING)
	{
		pszText->Append(" until the next row");
		return;
	}
	pszText->Append(" for ");
	pszText->Append(TimeToNanoseconds(psSignal->iLongest), 1);
	pszText->Append("ns");
}


//////////////////////////////////////////////////////////////////////////
//
// The resistance between the two pins, that their chips' views have or that
// of a resistor the circuit joins across (see
// CKicadSchemLogicimConverter::JoinSeriesResistors).
//
//////////////////////////////////////////////////////////////////////////
static void AppendKicadSchemSignalResistor(CKicadSchemDesign* pcDesign, SCircuitSignalFault* psSignal, SKicadSchemDesignPin* psPin, SKicadSchemDesignPin* psOther, CChars* pszText)
{
	SKicadSchemDesignResistor*	psResistor;
	float64						fOhms;
	size						i;

	fOhms = psSignal->fOhms;
	for (i = 0; (i < pcDesign->NumResistors()) && (fOhms == 0.0) && (psOther != NULL); i++)
	{
		psResistor = pcDesign->GetResistor(i);
		if (((psResistor->auiNets[0] == psPin->uiNet) && (psResistor->auiNets[1] == psOther->uiNet)) || ((psResistor->auiNets[1] == psPin->uiNet) && (psResistor->auiNets[0] == psOther->uiNet)))
		{
			fOhms = psResistor->fOhms;
		}
	}
	if (fOhms > 0.0)
	{
		pszText->Append(", through ");
		pszText->Append(fOhms, 0);
		pszText->Append(" ohms,");
	}
}


//////////////////////////////////////////////////////////////////////////
//
// What two inputs came closer than their chip needs: " changes 0.6ns before CP
// rises, which needs 2.0ns".  szOther is the clock's name.
//
//////////////////////////////////////////////////////////////////////////
static void AppendKicadSchemSignalTiming(SCircuitSignalFault* psSignal, const char* szOther, CChars* pszText)
{
	float64		fNeeded;
	float64		fHad;
	const char*	szWay;

	fNeeded = TimeToNanoseconds(psSignal->iNeeded);
	fHad = TimeToNanoseconds(psSignal->iNeeded - psSignal->iLongest);
	szWay = psSignal->bRising ? " rises" : " falls";
	if (psSignal->eFault == CSF_Pulse)
	{
		pszText->Append(psSignal->bRising ? " is low for " : " is high for ");
		pszText->Append(fHad, 1);
		pszText->Append("ns");
	}
	else if (psSignal->eFault == CSF_Steady)
	{
		pszText->Append(" changes ");
		pszText->Append(fNeeded - fHad, 1);
		pszText->Append("ns into a write of ");
		pszText->Append(fNeeded, 1);
		pszText->AppendList("ns, before ", szOther, szWay, NULL);
		return;
	}
	else
	{
		pszText->Append(" changes ");
		pszText->Append(fHad, 1);
		pszText->AppendList((psSignal->eFault == CSF_Setup) ? "ns before " : "ns after ", szOther, szWay, NULL);
	}
	pszText->Append(" and needs ");
	pszText->Append(fNeeded, 1);
	pszText->Append("ns");
}


//////////////////////////////////////////////////////////////////////////
//
// What's wrong, and the test and its row that has it for longest:
// "D0 and IC5's 1Q0 fight, through 220 ohms, for 9.8ns, as do 7 more pins
// (test Reads, row 3)".
//
//////////////////////////////////////////////////////////////////////////
static void AppendKicadSchemSignalText(CKicadSchemDesign* pcDesign, SCircuitSignalFault* psSignal, SKicadSchemDesignPin* psPin, CChars* pszText)
{
	SKicadSchemDesignPin*	psOther;
	const char*				szOther;
	size					uiMore;

	psOther = FindKicadSchemSignalPin(pcDesign, &psSignal->sOther);
	szOther = (psOther != NULL) ? psOther->pcPin->GetName() : psSignal->sOther.szPort.Text();
	pszText->Append(psPin->pcPin->GetName());
	if ((psSignal->eFault == CSF_Fight) && psSignal->sOther.szPart.Empty())
	{
		pszText->Append(" fights the supply it's on");
	}
	else if (psSignal->eFault == CSF_Fight)
	{
		pszText->Append(" and ");
		AppendKicadSchemSignalPin(&psSignal->sOther, psOther, pszText);
		pszText->Append(" fight");
		AppendKicadSchemSignalResistor(pcDesign, psSignal, psPin, psOther, pszText);
	}
	else if (psSignal->eFault == CSF_FloatingTaken)
	{
		pszText->AppendList(" floats as ", szOther, " takes it in", NULL);
	}
	else if (psSignal->IsTiming())
	{
		AppendKicadSchemSignalTiming(psSignal, szOther, pszText);
	}
	else if (psSignal->eFault == CSF_NotReset)
	{
		pszText->Append(" is still as it powered up after a reset");
		if (!psSignal->sOther.szPart.Empty())
		{
			pszText->Append(", which reaches ");
			AppendKicadSchemSignalPin(&psSignal->sOther, psOther, pszText);
		}
	}
	else
	{
		pszText->Append(" floats");
	}
	if ((psSignal->eFault == CSF_Fight) || (psSignal->eFault == CSF_Floating))
	{
		AppendKicadSchemSignalTime(psSignal, pszText);
	}
	uiMore = psSignal->aszPins.NumElements() - 1;
	if (uiMore > 0)
	{
		if (psSignal->eFault == CSF_NotReset)
		{
			pszText->Append((uiMore == 1) ? ", as is " : ", as are ");
		}
		else
		{
			pszText->Append((uiMore == 1) ? ", as does " : ", as do ");
		}
		pszText->Append(uiMore);
		pszText->Append((uiMore == 1) ? " more pin" : " more pins");
	}
	pszText->AppendList(psSignal->bAssumed ? ", unconfirmed: how long a pin takes to let go isn't measured" : "", " (test ", psSignal->szTest.Text(), ", row ", NULL);
	pszText->Append(psSignal->uiRow + 1);
	pszText->Append(')');
}


//////////////////////////////////////////////////////////////////////////
//
// The machine whose LogiCim file it is, NULL if it's none's.
//
//////////////////////////////////////////////////////////////////////////
static SKicadSchemMachine* FindKicadSchemMachine(CArrayKicadSchemMachine* pasMachines, const char* szFile)
{
	size	i;

	for (i = 0; i < pasMachines->NumElements(); i++)
	{
		if (IsSamePath(pasMachines->Get(i)->szFile.Text(), szFile))
		{
			return pasMachines->Get(i);
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether what a test found is of a schematic, or of a machine, rather than
// of a circuit drawn in LogiCim.
//
//////////////////////////////////////////////////////////////////////////
static bool IsKicadSchemTested(CArrayKicadSchemMachine* pasMachines, CChars* pszFile)
{
	return pszFile->EndsWith(KICAD_SCHEM_EXTENSION) || (FindKicadSchemMachine(pasMachines, pszFile->Text()) != NULL);
}


//////////////////////////////////////////////////////////////////////////
//
// The faults of the signals that LogiCim files' tests found, each at its pin
// in the schematic the file was converted from, or in that of the board of a
// machine that it's on.  Those of any other file are left out.  Sort must
// follow.  Those at a pin that isn't there are told of in paszUnplaced.
//
//////////////////////////////////////////////////////////////////////////
void AddKicadSchemSignalFaults(CCircuitSignalFaults* pcSignals, CArrayKicadSchemMachine* pasMachines, CKicadSchemReads* pcReads, CKicadSchemFaults* pcFaults, CArrayChars* paszUnplaced)
{
	static const EKicadSchemFault	aeFaults[] = { KSF_OutputsFight, KSF_ControlFloats, KSF_InputFloats, KSF_SetupShort, KSF_HoldShort, KSF_SetupShort, KSF_PulseShort, KSF_NotReset };
	CKicadSchemDesign		cDesign;
	SCircuitSignalFault*	psSignal;
	SKicadSchemDesignPin*	psPin;
	SKicadSchemMachine*		psMachine;
	CChars					szDesign;
	CChars					szName;
	CChars					szText;
	bool					bDesign;
	size					i;

	szDesign.Init();
	bDesign = false;
	for (i = 0; i < pcSignals->NumFaults(); i++)
	{
		psSignal = pcSignals->GetFault(i);
		if (!IsKicadSchemTested(pasMachines, &psSignal->szSchematic))
		{
			continue;
		}
		if (!bDesign || !psSignal->szSchematic.Equals(szDesign))
		{
			if (bDesign)
			{
				cDesign.Kill();
			}
			cDesign.Init(pcReads);
			psMachine = FindKicadSchemMachine(pasMachines, psSignal->szSchematic.Text());
			if (psMachine != NULL)
			{
				cDesign.Build(psMachine);
			}
			else
			{
				cDesign.Build(psSignal->szSchematic.Text());
			}
			szDesign.Set(psSignal->szSchematic.Text());
			bDesign = true;
		}
		psPin = FindKicadSchemSignalPin(&cDesign, &psSignal->sPin);
		szText.Init();
		if (psPin != NULL)
		{
			AppendKicadSchemSignalText(&cDesign, psSignal, psPin, &szText);
			pcFaults->Add(aeFaults[psSignal->eFault], &cDesign, psPin, szText.Text());
		}
		else
		{
			GetKicadSchemBoardName(psSignal->szSchematic.Text(), &szName);
			szText.AppendList(GetKicadSchemFaultName(aeFaults[psSignal->eFault]), ": ", szName.Text(), ", ", NULL);
			AppendKicadSchemSignalPin(&psSignal->sPin, NULL, &szText);
			paszUnplaced->Add(szText.Text());
			szName.Kill();
		}
		szText.Kill();
	}
	if (bDesign)
	{
		cDesign.Kill();
	}
	szDesign.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// What the tests couldn't tell of, a line each: "Top, IC5 (74AHCT74): its times
// aren't known".
//
//////////////////////////////////////////////////////////////////////////
void GetKicadSchemSignalsUnchecked(CCircuitSignalFaults* pcSignals, CArrayKicadSchemMachine* pasMachines, CArrayChars* paszUnchecked)
{
	SCircuitSignalFault*	psSignal;
	CChars					szName;
	CChars					szText;
	size					i;

	for (i = 0; i < pcSignals->NumUnchecked(); i++)
	{
		psSignal = pcSignals->GetUnchecked(i);
		if ((psSignal->eFault == CSF_PowerUpData) || !IsKicadSchemTested(pasMachines, &psSignal->szSchematic))
		{
			continue;
		}
		GetKicadSchemBoardName(psSignal->szSchematic.Text(), &szName);
		szText.Init(szName.Text());
		szText.Append(", ");
		if (psSignal->eFault == CSF_NoTimes)
		{
			szText.AppendList(psSignal->sPin.szPlace.Text(), psSignal->sPin.szPlace.Empty() ? "" : "/", psSignal->sPin.szPart.Text(), " (", psSignal->szPart.Text(), "): the times it needs aren't known", NULL);
		}
		else
		{
			AppendKicadSchemSignalPin(&psSignal->sPin, NULL, &szText);
			AppendKicadSchemSignalTiming(psSignal, psSignal->sOther.szPort.Text(), &szText);
			szText.AppendList(", but only as several inputs are driven at once (test ", psSignal->szTest.Text(), ", row ", NULL);
			szText.Append(psSignal->uiRow + 1);
			szText.Append(')');
		}
		paszUnchecked->Add(szText.Text());
		szText.Kill();
		szName.Kill();
	}
	paszUnchecked->QuickSort();
}


//////////////////////////////////////////////////////////////////////////
//
// The chips whose data a reset leaves as it powered up, a line each: "Top,
// B3/IC5's Q0 and 7 more pins (test Counts, row 2)".  One with a fault for it
// isn't told of again.
//
//////////////////////////////////////////////////////////////////////////
void GetKicadSchemPowerUpData(CCircuitSignalFaults* pcSignals, CArrayChars* paszData)
{
	SCircuitSignalFault*	psSignal;
	SCircuitSignalFault*	psFault;
	CChars					szName;
	CChars					szText;
	bool					bFault;
	size					uiMore;
	size					i;
	size					j;

	for (i = 0; i < pcSignals->NumUnchecked(); i++)
	{
		psSignal = pcSignals->GetUnchecked(i);
		bFault = false;
		for (j = 0; (j < pcSignals->NumFaults()) && !bFault; j++)
		{
			psFault = pcSignals->GetFault(j);
			bFault = (psFault->eFault == CSF_NotReset) && psFault->szSchematic.Equals(psSignal->szSchematic) && psFault->sPin.IsSamePart(&psSignal->sPin);
		}
		if (bFault || (psSignal->eFault != CSF_PowerUpData))
		{
			continue;
		}
		GetKicadSchemBoardName(psSignal->szSchematic.Text(), &szName);
		szText.Init(szName.Text());
		szText.Append(", ");
		AppendKicadSchemSignalPin(&psSignal->sPin, NULL, &szText);
		uiMore = psSignal->aszPins.NumElements() - 1;
		if (uiMore > 0)
		{
			szText.Append(" and ");
			szText.Append(uiMore);
			szText.Append((uiMore == 1) ? " more pin" : " more pins");
		}
		szText.AppendList(" (test ", psSignal->szTest.Text(), ", row ", NULL);
		szText.Append(psSignal->uiRow + 1);
		szText.Append(')');
		paszData->Add(szText.Text());
		szText.Kill();
		szName.Kill();
	}
	paszData->QuickSort();
}


//////////////////////////////////////////////////////////////////////////
//
// By schematic, then part, numbers in them in order.
//
//////////////////////////////////////////////////////////////////////////
static int CompareKicadSchemSignalChips(const void* pvChip1, const void* pvChip2)
{
	SCircuitSignalChip*	psChip1;
	SCircuitSignalChip*	psChip2;
	int					iResult;

	psChip1 = *(SCircuitSignalChip**)pvChip1;
	psChip2 = *(SCircuitSignalChip**)pvChip2;
	iResult = StringCompare(psChip1->szSchematic.Text(), psChip2->szSchematic.Text());
	return (iResult != 0) ? iResult : CompareNumberedNames(psChip1->szPart.Text(), psChip2->szPart.Text());
}


//////////////////////////////////////////////////////////////////////////
//
// The chips of which no test changed an output, a line for each board: "Top: IC1,
// IC5".
//
//////////////////////////////////////////////////////////////////////////
void GetKicadSchemStillChips(CCircuitSignalFaults* pcSignals, CArrayChars* paszChips)
{
	CArrayTemplatePtr<SCircuitSignalChip>	apsChips;
	SCircuitSignalChip*						psChip;
	CChars									szName;
	CChars									szText;
	size									i;

	apsChips.Init();
	for (i = 0; i < pcSignals->NumChips(); i++)
	{
		psChip = pcSignals->GetChip(i);
		if (!psChip->bSwitched)
		{
			apsChips.Add(psChip);
		}
	}
	apsChips.QuickSort(CompareKicadSchemSignalChips);
	szText.Init();
	for (i = 0; i < apsChips.NumElements(); i++)
	{
		psChip = apsChips.GetPtr(i);
		if ((i == 0) || !psChip->szSchematic.Equals(apsChips.GetPtr(i - 1)->szSchematic))
		{
			GetKicadSchemBoardName(psChip->szSchematic.Text(), &szName);
			szText.Set(szName.Text());
			szText.Append(": ");
			szName.Kill();
		}
		else
		{
			szText.Append(", ");
		}
		szText.Append(psChip->szPart.Text());
		if ((i + 1 == apsChips.NumElements()) || !psChip->szSchematic.Equals(apsChips.GetPtr(i + 1)->szSchematic))
		{
			paszChips->Add(szText.Text());
		}
	}
	szText.Kill();
	apsChips.Kill();
	paszChips->QuickSort();
}
