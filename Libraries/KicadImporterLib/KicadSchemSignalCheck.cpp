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
// What's wrong, and the test and its row that has it for longest:
// "D0 and IC5's 1Q0 fight, through 220 ohms, for 9.8ns, as do 7 more pins
// (test Reads, row 3)".
//
//////////////////////////////////////////////////////////////////////////
static void AppendKicadSchemSignalText(CKicadSchemDesign* pcDesign, SCircuitSignalFault* psSignal, SKicadSchemDesignPin* psPin, CChars* pszText)
{
	SKicadSchemDesignPin*	psOther;
	size					uiMore;

	psOther = FindKicadSchemSignalPin(pcDesign, &psSignal->sOther);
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
		pszText->AppendList(" floats as ", (psOther != NULL) ? psOther->pcPin->GetName() : psSignal->sOther.szPort.Text(), " takes it in", NULL);
	}
	else
	{
		pszText->Append(" floats");
	}
	if (psSignal->eFault != CSF_FloatingTaken)
	{
		AppendKicadSchemSignalTime(psSignal, pszText);
	}
	uiMore = psSignal->aszPins.NumElements() - 1;
	if (uiMore > 0)
	{
		pszText->Append((uiMore == 1) ? ", as does " : ", as do ");
		pszText->Append(uiMore);
		pszText->Append((uiMore == 1) ? " more pin" : " more pins");
	}
	pszText->AppendList(psSignal->bAssumed ? ", unconfirmed: how long a pin takes to let go isn't measured" : "", " (test ", psSignal->szTest.Text(), ", row ", NULL);
	pszText->Append(psSignal->uiRow + 1);
	pszText->Append(')');
}


//////////////////////////////////////////////////////////////////////////
//
// The faults of the signals that LogiCim files' tests found, each at its pin
// in the schematic the file was converted from.  Sort must follow.  Those at a
// pin that isn't there are told of in paszUnplaced.
//
//////////////////////////////////////////////////////////////////////////
void AddKicadSchemSignalFaults(CCircuitSignalFaults* pcSignals, CKicadSchemReads* pcReads, CKicadSchemFaults* pcFaults, CArrayChars* paszUnplaced)
{
	static const EKicadSchemFault	aeFaults[] = { KSF_OutputsFight, KSF_ControlFloats, KSF_InputFloats };
	CKicadSchemDesign		cDesign;
	SCircuitSignalFault*	psSignal;
	SKicadSchemDesignPin*	psPin;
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
		if (!bDesign || !psSignal->szSchematic.Equals(szDesign))
		{
			if (bDesign)
			{
				cDesign.Kill();
			}
			cDesign.Init(pcReads);
			cDesign.Build(psSignal->szSchematic.Text());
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

