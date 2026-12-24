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
#include "BaseLib/Logger.h"
#include "MicroprocessorLib/LongTime.h"
#include "MicroprocessorLib/ResetSupervisor.h"
#include "MicroprocessorLib/PowerPinNames.h"
#include "LogicimLib/Logic74Parts.h"
#include "LogicimLib/PowerSourceView.h"
#include "LogicimLib/RegulatorView.h"
#include "LogicimLib/ResetSupervisorView.h"
#include "LogicimLib/ClockView.h"
#include "KicadSchemLogicFunction.h"
#include "KicadSchemLogicPins.h"
#include "LogicimLib/AnalogComparatorView.h"
#include "LogicimLib/ComponentPlacement.h"
#include "KicadSchemSupplyNames.h"
#include "KicadSchemLogicimConverter.h"


//////////////////////////////////////////////////////////////////////////
//
// The numbers of the symbol's part's VCC(B) pins, "23,24", or NULL if it
// hasn't a second supply.
//
//////////////////////////////////////////////////////////////////////////
static const char* GetKicadSchemSecondVccPins(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol)
{
	SKicadSchemLogicPart	sPart;
	SLogic74PartType		sType;
	const char*				szPins;

	sPart.Init(pcSymbol, pcLibSymbol);
	szPins = (sPart.Parse74Part() && FindLogic74Part(&sType, sPart.szPartType.Text())) ? sType.psPart->szSecondVccPins : NULL;
	sPart.Kill();
	return szPins;
}


//////////////////////////////////////////////////////////////////////////
//
// Which supply a power pin is, szSecondPins the part's VCC(B) pins.
//
//////////////////////////////////////////////////////////////////////////
static EKicadSchemPowerPin GetKicadSchemPowerPin(CKicadSchemLibPin* pcPin, const char* szSecondPins)
{
	CChars			szPins;
	CArrayChars		aszPins;
	bool			bSecond;

	if (IsKicadSchemGroundName(pcPin->GetName()))
	{
		return KSPP_Ground;
	}
	if (szSecondPins == NULL)
	{
		return KSPP_Vcc;
	}
	szPins.Init(szSecondPins);
	aszPins.Init();
	szPins.Split(&aszPins, ',');
	bSecond = aszPins.Contains(pcPin->GetNumber());
	aszPins.Kill();
	szPins.Kill();
	return bSecond ? KSPP_SecondVcc : KSPP_Vcc;
}


//////////////////////////////////////////////////////////////////////////
//
// The nets of the symbol's power pins (its power inputs, or pins named
// as power but not "NC") of the supply ePower, added to papcNets.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::GetPowerPinNets(CKicadSchemSymbol* pcSymbol, EKicadSchemPowerPin ePower, CArrayTemplatePtr<CKicadSchemNet>* papcNets)
{
	CKicadSchemLibSymbol*	pcLibSymbol;
	CKicadSchemLibPin*		pcPin;
	CKicadSchemSubnet*		pcSubnet;
	size					i;
	const char*				szSecondPins;

	pcLibSymbol = mpcFile->GetLibSymbol(pcSymbol);
	if (pcLibSymbol == NULL)
	{
		return;
	}
	szSecondPins = GetKicadSchemSecondVccPins(pcSymbol, pcLibSymbol);
	for (i = 0; i < pcLibSymbol->NumPins(); i++)
	{
		pcPin = pcLibSymbol->GetPin(i);
		if (!pcSymbol->IsUnitPin(pcPin) || (GetKicadSchemPowerPin(pcPin, szSecondPins) != ePower))
		{
			continue;
		}
		if (((pcPin->GetType() != KSPT_PowerIn) && !IsKicadSchemPowerPinName(pcPin->GetName())) || IsKicadSchemNoConnectName(pcPin->GetName()))
		{
			continue;
		}
		pcSubnet = mpcNetlist->GetPinSubnet(pcSymbol, pcPin);
		if ((pcSubnet != NULL) && (pcSubnet->GetNet() != NULL))
		{
			papcNets->Add(pcSubnet->GetNet());
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The net of the first of the part's power pins of the supply ePower, in
// any of its units (each a symbol with its reference).  NULL if it
// has none.
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemNet* CKicadSchemLogicimConverter::GetPowerPinNet(CKicadSchemSymbol* pcSymbol, EKicadSchemPowerPin ePower)
{
	CArrayTemplatePtr<CKicadSchemNet>	apcNets;
	CKicadSchemSymbol*					pcUnit;
	CKicadSchemNet*						pcNet;
	size								i;

	apcNets.Init();
	for (i = 0; (i < mpcFile->NumSymbols()) && (apcNets.NumElements() == 0); i++)
	{
		pcUnit = mpcFile->GetSymbol(i);
		if ((pcUnit == pcSymbol) || (StringCompare(pcUnit->GetReference(), pcSymbol->GetReference()) == 0))
		{
			GetPowerPinNets(pcUnit, ePower, &apcNets);
		}
	}
	pcNet = apcNets.SafeGetPtr(0);
	apcNets.Kill();
	return pcNet;
}


//////////////////////////////////////////////////////////////////////////
//
// The power rails: the nets the parts' power pins are on and the nets of
// the regulators' inputs, outputs and grounds.  Their subnets count as drawn
// (IsSubnetDrawn), so their supplies are made, as the hidden power pins
// on them need.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::FindRailNets(void)
{
	size						i;
	SKicadSchemLogicimItem*		psItem;
	CIntegratedCircuitView*		pcIntegratedCircuit;
	CKicadSchemNet*				apcNets[3];
	size						j;

	for (i = 0; i < mcModel.NumItems(); i++)
	{
		psItem = mcModel.GetItem(i);
		pcIntegratedCircuit = psItem->pcView->GetIntegratedCircuitView();
		if ((psItem->pcSymbol == NULL) || (pcIntegratedCircuit == NULL) || pcIntegratedCircuit->IsExplicitPowerPorts())
		{
			continue;
		}
		apcNets[0] = GetPowerPinNet(psItem->pcSymbol, KSPP_Vcc);
		apcNets[1] = GetPowerPinNet(psItem->pcSymbol, KSPP_SecondVcc);
		apcNets[2] = GetPowerPinNet(psItem->pcSymbol, KSPP_Ground);
		for (j = 0; j < 3; j++)
		{
			if ((apcNets[j] != NULL) && !IsRailNet(apcNets[j]))
			{
				mapcRailNets.Add(apcNets[j]);
			}
		}
	}
	muiPartRailNets = mapcRailNets.NumElements();
	for (i = 0; i < masRegulated.NumElements(); i++)
	{
		apcNets[0] = masRegulated.Get(i)->pcNet;
		apcNets[1] = masRegulated.Get(i)->pcFeed;
		apcNets[2] = masRegulated.Get(i)->pcGround;
		for (j = 0; j < 3; j++)
		{
			if ((apcNets[j] != NULL) && !IsRailNet(apcNets[j]))
			{
				mapcRailNets.Add(apcNets[j]);
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::IsRailNet(CKicadSchemNet* pcNet)
{
	return (pcNet != NULL) && (mapcRailNets.Find(pcNet) != ARRAY_ELEMENT_NOT_FOUND);
}


//////////////////////////////////////////////////////////////////////////
//
// Whether a part's power pin is on the net, not only a regulator's.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::IsPartRailNet(CKicadSchemNet* pcNet)
{
	size	uiIndex;

	uiIndex = (pcNet != NULL) ? mapcRailNets.Find(pcNet) : ARRAY_ELEMENT_NOT_FOUND;
	return (uiIndex != ARRAY_ELEMENT_NOT_FOUND) && (uiIndex < muiPartRailNets);
}


//////////////////////////////////////////////////////////////////////////
//
// Whether a supply is on the net: a power symbol's, a label's or a
// regulator's (see AddRegulatorSupplies).
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::HasNetSupply(CKicadSchemNet* pcNet)
{
	return (pcNet != NULL) && (HasSupply(pcNet) || (GetNetRegulatedVoltage(pcNet) > 0));
}


//////////////////////////////////////////////////////////////////////////
//
// Each regulator a Regulator on its output's rail, at its symbol, its OUT,
// IN and GND wired to what's drawn on its output, input and ground pins,
// unless a power symbol already supplies its output.  Nothing is implied:
// a regulator whose input or ground has no supply stays off.  A
// regulator with outputs on more than one net (a tab on its own) is one
// Regulator, on the net a part's power pin is on if one is.  Its dropout
// and rise time are its part's (see GetKicadSchemRegulatorPart).
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::AddRegulatorSupplies(void)
{
	size							i;
	size							j;
	SKicadSchemLogicimRegulated*	psRegulated;
	SKicadSchemLogicimRegulated*	psOther;
	CRegulatorView*					pcView;
	SKicadSchemRegulatorPart*		psPart;
	size							uiItem;
	bool							bDone;

	for (i = 0; i < masRegulated.NumElements(); i++)
	{
		psRegulated = masRegulated.Get(i);
		bDone = false;
		for (j = 0; (j < masRegulated.NumElements()) && !bDone; j++)
		{
			psOther = masRegulated.Get(j);
			if ((j != i) && (psOther->pcSymbol == psRegulated->pcSymbol))
			{
				//The other output is the one: earlier, or the one a part is powered from when this one isn't.
				bDone = IsPartRailNet(psOther->pcNet) ? !IsPartRailNet(psRegulated->pcNet) || (j < i) : !IsPartRailNet(psRegulated->pcNet) && (j < i);
			}
		}
		if (bDone || HasSupply(psRegulated->pcNet))
		{
			continue;
		}
		psPart = GetKicadSchemRegulatorPart(psRegulated->pcSymbol->GetValue());
		pcView = NewMalloc<CRegulatorView>();
		pcView->Init(0, 0, ROT_East, psRegulated->pcSymbol->GetReference(), psRegulated->fVoltage, psPart->fDropout, psRegulated->pcSymbol->GetValue());
		pcView->SetRiseTime(NanosecondsToTime(psPart->iRiseNanoseconds));
		pcView->SetRail(psRegulated->pcNet->GetName());
		uiItem = mcModel.AddItem(pcView, KSLIK_Part, psRegulated->pcSymbol->GetPosition(), NULL, psRegulated->pcSymbol);
		AddPinTerminal(psRegulated->pcOutputSymbol, psRegulated->pcOutput, pcView->GetPortView(POWER_PIN_POWER), uiItem);
		AddPinTerminal(psRegulated->pcSymbol, psRegulated->pcInput, pcView->GetPortView(POWER_PIN_FEED), uiItem);
		AddPinTerminal(psRegulated->pcSymbol, psRegulated->pcGroundPin, pcView->GetPortView(POWER_PIN_GND), uiItem);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Each part whose VCC and GND nets have supplies on them is on those nets
// as power rails, its power pins hidden and joined to them by name; one
// whose nets don't keeps its implied power.  The supplies on the rails
// are on them too, so they join every part on the rail wherever they're
// drawn.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::ApplyPowerRails(void)
{
	size						i;
	SKicadSchemLogicimItem*		psItem;
	CIntegratedCircuitView*		pcIntegratedCircuit;
	CKicadSchemNet*				pcVcc;
	CKicadSchemNet*				pcSecondVcc;
	CKicadSchemNet*				pcGnd;
	size						uiTerminal;
	CKicadSchemNet*				pcNet;

	for (i = 0; i < mcModel.NumItems(); i++)
	{
		psItem = mcModel.GetItem(i);
		pcIntegratedCircuit = psItem->pcView->GetIntegratedCircuitView();
		if ((psItem->pcSymbol != NULL) && (pcIntegratedCircuit != NULL) && !pcIntegratedCircuit->IsExplicitPowerPorts())
		{
			pcVcc = GetPowerPinNet(psItem->pcSymbol, KSPP_Vcc);
			pcSecondVcc = GetPowerPinNet(psItem->pcSymbol, KSPP_SecondVcc);
			pcGnd = GetPowerPinNet(psItem->pcSymbol, KSPP_Ground);
			if (HasNetSupply(pcVcc) && HasNetSupply(pcGnd) && (!pcIntegratedCircuit->HasTwoSupplies() || HasNetSupply(pcSecondVcc)))
			{
				pcIntegratedCircuit->SetPowerRails(pcVcc->GetName(), pcGnd->GetName(), (pcSecondVcc != NULL) ? pcSecondVcc->GetName() : NULL);
			}
		}
		else if (psItem->eKind == KSLIK_Supply)
		{
			uiTerminal = mcModel.FirstItemTerminal(i);
			pcNet = (uiTerminal != ARRAY_ELEMENT_NOT_FOUND) ? mcModel.GetTerminal(uiTerminal)->pcSubnet->GetNet() : NULL;
			if (IsRailNet(pcNet))
			{
				((CPowerSourceView*)psItem->pcView)->SetRail(pcNet->GetName());
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// An oscillator (GetKicadSchemOscillatorFrequency) as a clock of its
// frequency, its OUT pin its output and its EN, if the sheet connects one, its
// enable.  An E/D nothing is on is pulled up inside, so it's left out.  A unit
// with neither is its power's, which isn't drawn.  False if the symbol isn't
// one.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::AddOscillator(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol)
{
	float64				fFrequency;
	CKicadSchemLibPin*	pcOutput;
	CKicadSchemLibPin*	pcEnable;
	CClockView*			pcView;
	size				uiItem;

	fFrequency = GetKicadSchemOscillatorFrequency(pcSymbol->GetValue());
	if (fFrequency == 0)
	{
		return false;
	}
	pcOutput = FindKicadSchemNamedPin(pcSymbol, pcLibSymbol, "OUT");
	if (pcOutput == NULL)
	{
		return true;
	}
	pcEnable = FindKicadSchemNamedPin(pcSymbol, pcLibSymbol, "EN");
	pcView = NewMalloc<CClockView>();
	pcView->Init(0, 0, GetKicadSchemRotation(ROT_East, pcSymbol->GetAngle()), pcSymbol->GetReference(), PLACED_FAMILY, false, fFrequency, false, pcEnable != NULL);
	uiItem = AddPartView(pcView, pcSymbol);
	AddPinTerminal(pcSymbol, pcOutput, pcView->GetPortView("Output"), uiItem);
	if (pcEnable != NULL)
	{
		AddPinTerminal(pcSymbol, pcEnable, pcView->GetPortView("Enable"), uiItem);
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// A DS1813 (its value says) as a reset supervisor with its trip voltage,
// its RST pin its reset.  False if the symbol isn't one.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::AddSupervisor(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol)
{
	float32					fTripVoltage;
	CResetSupervisorView*	pcView;
	size					uiItem;

	fTripVoltage = GetKicadSchemSupervisorTripVoltage(pcSymbol->GetValue());
	if (fTripVoltage == 0.0f)
	{
		return false;
	}
	pcView = NewMalloc<CResetSupervisorView>();
	pcView->Init(0, 0, ROT_East, pcSymbol->GetReference(), PLACED_FAMILY, false, fTripVoltage, NanosecondsToTime((int64)RESET_SUPERVISOR_RESET_TIME));
	uiItem = AddPartView(pcView, pcSymbol);
	AddNamedPinTerminals(pcSymbol, pcLibSymbol, pcView, uiItem);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// A comparator on the list (IsKicadSchemComparatorPart, a MAX9010) as an
// analog comparator, its IN+, IN- and OUT pins its ports.  False if the
// symbol isn't one.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemLogicimConverter::AddAnalogComparator(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol)
{
	CAnalogComparatorView*	pcView;
	size					uiItem;

	if (!IsKicadSchemComparatorPart(pcSymbol->GetValue()))
	{
		return false;
	}
	pcView = NewMalloc<CAnalogComparatorView>();
	pcView->Init(0, 0, ROT_East, pcSymbol->GetReference(), PLACED_FAMILY, false);
	uiItem = AddPartView(pcView, pcSymbol);
	AddNamedPinTerminals(pcSymbol, pcLibSymbol, pcView, uiItem);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The view, at the origin, as the symbol's: the item it is.
//
//////////////////////////////////////////////////////////////////////////
size CKicadSchemLogicimConverter::AddPartView(CComponentView* pcView, CKicadSchemSymbol* pcSymbol)
{
	return mcModel.AddItem(pcView, KSLIK_Part, pcSymbol->GetPosition(), NULL, pcSymbol);
}


//////////////////////////////////////////////////////////////////////////
//
// Each of the symbol's unit's pins whose name, active low marks aside
// ("~{RST}" is RST), is one of the view's ports, as it is or in capitals, as a
// terminal of it.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::AddNamedPinTerminals(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol, CComponentView* pcView, size uiItem)
{
	size				i;
	CKicadSchemLibPin*	pcPin;
	CChars				szName;
	CPortView*			pcPortView;

	for (i = 0; i < pcLibSymbol->NumPins(); i++)
	{
		pcPin = pcLibSymbol->GetPin(i);
		if (!pcSymbol->IsUnitPin(pcPin))
		{
			continue;
		}
		szName.Init(pcPin->GetName());
		szName.Replace("~{", "");
		szName.Replace("}", "");
		pcPortView = pcView->GetPortView(szName.Text());
		if (pcPortView == NULL)
		{
			szName.UpperCase();
			pcPortView = pcView->GetPortView(szName.Text());
		}
		if (pcPortView != NULL)
		{
			AddLinkedPinTerminal(pcSymbol, pcPin, pcPortView, uiItem);
		}
		szName.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The pin as the port's terminal, unless another pin already is: a part's
// pins that are joined inside it are one port, and their net's labels join them
// on the sheet.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemLogicimConverter::AddLinkedPinTerminal(CKicadSchemSymbol* pcSymbol, CKicadSchemLibPin* pcPin, CPortView* pcPortView, size uiItem)
{
	size				uiTerminal;
	CKicadSchemNet*		pcNet;

	uiTerminal = mcModel.FindPortTerminal(pcPortView);
	if (uiTerminal == ARRAY_ELEMENT_NOT_FOUND)
	{
		AddPinTerminal(pcSymbol, pcPin, pcPortView, uiItem);
		return;
	}
	pcNet = GetKicadSchemPinNet(mpcNetlist, pcSymbol, pcPin);
	if (IsPinJoined(pcSymbol, pcPin) && (pcNet != mcModel.GetTerminal(uiTerminal)->pcSubnet->GetNet()))
	{
		gcLogger.Warning2(__METHOD__, " Pin [", pcPin->GetNumber(), "] of [", pcSymbol->GetReference(), "] is joined inside it to a pin on another net than [", pcNet->GetName(), "], which isn't simulated.", NULL);
	}
}

