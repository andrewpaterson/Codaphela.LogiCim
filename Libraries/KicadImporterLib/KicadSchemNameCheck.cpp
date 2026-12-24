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
#include "KicadSchemSupplyNames.h"
#include "KicadSchemNameCheck.h"


//Fewer bits than this in order, or in the opposite order, may be so by chance.
#define KICAD_SCHEM_LEAST_BUS_BITS	3


//////////////////////////////////////////////////////////////////////////
//
// Whether the name says the pin has nothing on it, or says nothing.
//
//////////////////////////////////////////////////////////////////////////
static bool IsKicadSchemUnnamed(const char* szName)
{
	//noinspection HelperBypassed: IsSamePath compares paths; this is a name.
	return StrEmpty(szName) || (StringCompare(szName, "~") == 0) || IsKicadSchemNoConnectName(szName);
}


//////////////////////////////////////////////////////////////////////////
//
// The name with nothing but its letters and digits, in lower case, as the same
// signal is "~{Write Read Start}" on one side and "~{Write_Read_Start}" on the
// other, but with a "~" first if it's active low.  pszPlain is initialised.
//
//////////////////////////////////////////////////////////////////////////
static void GetKicadSchemPlainName(const char* szName, CChars* pszPlain)
{
	size	i;

	pszPlain->Clear();
	pszPlain->Append((strncmp(szName, "~{", 2) == 0) ? "~" : "");
	for (i = 0; szName[i] != '\0'; i++)
	{
		if (IsAsciiNameCharacter(szName[i]) && (szName[i] != '_'))
		{
			pszPlain->Append(ToLower(szName[i]));
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The bus and the bit the name is of: its last number, and what's left without
// it, "~ad#" and 3 for "~{AD}_{3}".  A voltage isn't one, as in "D3_{5V}".  False
// if it has no number.  pszBus is initialised.
//
//////////////////////////////////////////////////////////////////////////
static bool GetKicadSchemBusBit(const char* szName, CChars* pszBus, int32* piBit)
{
	CChars	szPart;
	size	uiStart;
	size	uiNumDigits;
	size	uiNum;
	size	i;

	uiStart = 0;
	uiNumDigits = 0;
	for (i = 0; szName[i] != '\0'; i += uiNum + 1)
	{
		for (uiNum = 0; IsKicadSchemDigit(szName[i + uiNum]); uiNum++)
		{
		}
		if ((uiNum > 0) && (szName[i + uiNum] != 'V'))
		{
			uiStart = i;
			uiNumDigits = uiNum;
		}
		if (szName[i + uiNum] == '\0')
		{
			break;
		}
	}
	if ((uiNumDigits == 0) || (uiNumDigits > 4))
	{
		return false;
	}
	*piBit = atoi(&szName[uiStart]);
	szPart.Init(szName, 0, uiStart);
	GetKicadSchemPlainName(szPart.Text(), pszBus);
	szPart.Kill();
	pszBus->Append('#');
	szPart.Init();
	GetKicadSchemPlainName(&szName[uiStart + uiNumDigits], &szPart);
	pszBus->Append(&szPart);
	szPart.Kill();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the second pin, of the first's group, has the first one's bit through
// a buffer: "A0" and "B0", or "A0" and "Y0".  An adder's A0 and B0 are both
// inputs.
//
//////////////////////////////////////////////////////////////////////////
static bool IsKicadSchemBuffered(SKicadSchemCarryPin* psPin1, SKicadSchemCarryPin* psPin2)
{
	return (psPin1->cLetter == 'A') && ((psPin2->cLetter == 'B') || (psPin2->cLetter == 'Y')) && (psPin1->iBit == psPin2->iBit) && (psPin1->iBit >= 0) &&
		((psPin1->psPin->pcPin->GetType() != KSPT_Input) || (psPin2->psPin->pcPin->GetType() != KSPT_Input));
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the first pin is one of those the second, of its group, may be joined
// to: a multiplexer's "1I0" and "1Y", or a bus switch's "1B1" and "1A".
//
//////////////////////////////////////////////////////////////////////////
static bool IsKicadSchemMultiplexed(SKicadSchemCarryPin* psPin1, SKicadSchemCarryPin* psPin2)
{
	return !psPin1->szGroup.Empty() && (psPin1->iBit >= 0) && (psPin2->iBit < 0) && (((psPin1->cLetter == 'I') && (psPin2->cLetter == 'Y')) || ((psPin1->cLetter == 'B') && (psPin2->cLetter == 'A')));
}


//////////////////////////////////////////////////////////////////////////
//
// By group, bus and bit.
//
//////////////////////////////////////////////////////////////////////////
static int CompareKicadSchemBusLabels(const void* pvLabel1, const void* pvLabel2)
{
	SKicadSchemBusLabel*	psLabel1;
	SKicadSchemBusLabel*	psLabel2;

	psLabel1 = (SKicadSchemBusLabel*)pvLabel1;
	psLabel2 = (SKicadSchemBusLabel*)pvLabel2;
	if (psLabel1->uiGroup != psLabel2->uiGroup)
	{
		return (psLabel1->uiGroup < psLabel2->uiGroup) ? -1 : 1;
	}
	if (psLabel1->uiBus != psLabel2->uiBus)
	{
		return (psLabel1->uiBus < psLabel2->uiBus) ? -1 : 1;
	}
	return psLabel1->iBit - psLabel2->iBit;
}


//////////////////////////////////////////////////////////////////////////
//
// The bits of one relation are equal.  Those that nets carry come before those
// that go through something, and those of joined boards are last.
//
//////////////////////////////////////////////////////////////////////////
static int CompareKicadSchemBusRelations(SKicadSchemBusBit* psBit1, SKicadSchemBusBit* psBit2)
{
	bool	bCarried1;
	bool	bCarried2;

	bCarried1 = psBit1->uiThrough == ARRAY_ELEMENT_NOT_FOUND;
	bCarried2 = psBit2->uiThrough == ARRAY_ELEMENT_NOT_FOUND;
	if (psBit1->bJoin != psBit2->bJoin)
	{
		return psBit1->bJoin ? 1 : -1;
	}
	if (bCarried1 != bCarried2)
	{
		return bCarried1 ? -1 : 1;
	}
	if (psBit1->uiPlace != psBit2->uiPlace)
	{
		return (psBit1->uiPlace < psBit2->uiPlace) ? -1 : 1;
	}
	if (psBit1->uiThrough != psBit2->uiThrough)
	{
		return (psBit1->uiThrough < psBit2->uiThrough) ? -1 : 1;
	}
	if (psBit1->auiBuses[0] != psBit2->auiBuses[0])
	{
		return (psBit1->auiBuses[0] < psBit2->auiBuses[0]) ? -1 : 1;
	}
	if (psBit1->auiBuses[1] != psBit2->auiBuses[1])
	{
		return (psBit1->auiBuses[1] < psBit2->auiBuses[1]) ? -1 : 1;
	}
	return 0;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static int CompareKicadSchemBusBits(const void* pvBit1, const void* pvBit2)
{
	SKicadSchemBusBit*	psBit1;
	SKicadSchemBusBit*	psBit2;
	int					iResult;

	psBit1 = (SKicadSchemBusBit*)pvBit1;
	psBit2 = (SKicadSchemBusBit*)pvBit2;
	iResult = CompareKicadSchemBusRelations(psBit1, psBit2);
	if (iResult != 0)
	{
		return iResult;
	}
	return (psBit1->aiBits[0] != psBit2->aiBits[0]) ? (psBit1->aiBits[0] - psBit2->aiBits[0]) : (psBit1->aiBits[1] - psBit2->aiBits[1]);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::Init(CKicadSchemDesign* pcDesign, CKicadSchemSupplyCheck* pcSupplies, CKicadSchemFaults* pcFaults)
{
	mpcDesign = pcDesign;
	mpcSupplies = pcSupplies;
	mpcFaults = pcFaults;
	mcBuses.Init();
	mcCarried.Init();
	masCarries.Init();
	masLabels.Init();
	mauiFirsts.Init();
	masBits.Init();
	masRelations.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::Kill(void)
{
	masRelations.Kill();
	masBits.Kill();
	mauiFirsts.Kill();
	masLabels.Kill();
	masCarries.Kill();
	mcCarried.Kill();
	mcBuses.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The supplies are checked before (CKicadSchemSupplyCheck::Check).
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::Check(void)
{
	size	uiPlace;

	CheckSignals();
	FollowBits();
	for (uiPlace = 0; uiPlace < mpcDesign->NumPlaces(); uiPlace++)
	{
		FindLabels(uiPlace);
		FindBits(uiPlace);
	}
	FindJoinBits();
	FindRelations();
	CheckBuses();
}


//////////////////////////////////////////////////////////////////////////
//
// Whether two connectors are plugged together there, or else a board's symbol
// stands for the board.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemNameCheck::IsPlug(SKicadSchemJoin* psJoin) { return mpcDesign->GetPlace(psJoin->uiOther)->uiParent != psJoin->sPin.uiPlace; }


//////////////////////////////////////////////////////////////////////////
//
// The name the schematic gives the net, NULL if it gives none or it's a
// supply's, which is checked as one.
//
//////////////////////////////////////////////////////////////////////////
const char* CKicadSchemNameCheck::GetSignal(CKicadSchemNet* pcNet)
{
	return ((pcNet != NULL) && (pcNet->GetNameSource() != KSNNS_Pin) && !IsKicadSchemSupplyLabel(pcNet->GetName())) ? pcNet->GetName() : NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Each connection's joins are together in the design's.  A plug's are there from
// both its sides, and are checked from the first.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::CheckSignals(void)
{
	SKicadSchemJoin*	psFirst;
	SKicadSchemJoin*	psJoin;
	size				uiNumJoins;
	size				i;
	size				j;

	for (i = 0; i < mpcDesign->NumJoins(); i += uiNumJoins)
	{
		psFirst = mpcDesign->GetJoin(i);
		for (uiNumJoins = 1; i + uiNumJoins < mpcDesign->NumJoins(); uiNumJoins++)
		{
			psJoin = mpcDesign->GetJoin(i + uiNumJoins);
			if ((psJoin->sPin.pcSymbol != psFirst->sPin.pcSymbol) || (psJoin->sPin.uiPlace != psFirst->sPin.uiPlace) || (psJoin->uiOther != psFirst->uiOther))
			{
				break;
			}
		}
		if (IsPlug(psFirst))
		{
			if (psFirst->sPin.uiPlace < psFirst->uiOther)
			{
				CheckMoved(i, uiNumJoins, false);
			}
		}
		else if (!CheckMoved(i, uiNumJoins, true))
		{
			CheckMoved(i, uiNumJoins, false);
		}
		for (j = 0; (j < uiNumJoins) && !IsPlug(psFirst); j++)
		{
			CheckOpen(i, uiNumJoins, mpcDesign->GetJoin(i + j));
		}
		CheckGrounds(i, uiNumJoins);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The connection's pins whose signal on the other side is one this side has on
// another pin, where the other side has something else: one fault, told of the
// first of them.  False if there are none.  With bSymbol this side's names are
// the ones the board's symbol has for its pins, or else those of the nets they're
// on.  Nets' names that are bits of buses are followed instead (see CheckBuses).
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemNameCheck::CheckMoved(size uiFirst, size uiNumJoins, bool bSymbol)
{
	CArrayChars			aszOther;
	CArrayChars			aszThis;
	CChars				szText;
	SKicadSchemJoin*	psJoin;
	SKicadSchemJoin*	psMoved;
	size				uiMoved;
	size				i;
	size				j;

	aszOther.Init();
	aszThis.Init();
	for (i = 0; i < uiNumJoins; i++)
	{
		psJoin = mpcDesign->GetJoin(uiFirst + i);
		AddPlainName(GetSignal(psJoin->pcOtherNet), bSymbol, &aszOther);
		AddPlainName(bSymbol ? psJoin->sPin.pcPin->GetName() : GetSignal(psJoin->sPin.pcNet), bSymbol, &aszThis);
	}

	psMoved = NULL;
	uiMoved = 0;
	szText.Init();
	for (i = 0; i < uiNumJoins; i++)
	{
		for (j = 0; (j < uiNumJoins) && !aszOther.Get(i)->Empty() && !aszThis.Get(i)->Equals(aszOther.GetText(i)); j++)
		{
			//A net's name with more to it, "~{Reset}" and "~{Reset}_{5V}", is the signal's too.
			if (aszThis.Get(j)->Equals(aszOther.GetText(i)) && !(bSymbol ? aszOther.Get(j)->Equals(aszOther.GetText(i)) : aszOther.Get(j)->StartsWith(aszOther.GetText(i))))
			{
				if (psMoved == NULL)
				{
					psMoved = mpcDesign->GetJoin(uiFirst + i);
					szText.Append("the other board has its ");
					szText.Append(psMoved->pcOtherNet->GetName());
					szText.Append(bSymbol ? " here, which the symbol has on pin " : " here, and the net of that name is on pin ");
					szText.Append(mpcDesign->GetJoin(uiFirst + j)->sPin.pcPin->GetNumber());
				}
				uiMoved++;
				break;
			}
		}
	}
	if (psMoved != NULL)
	{
		if (uiMoved > 1)
		{
			szText.Append(", one of ");
			szText.Append(uiMoved);
			szText.Append(" that are on other pins");
		}
		mpcFaults->Add(KSF_SignalMoved, mpcDesign, &psMoved->sPin, szText.Text());
	}
	szText.Kill();
	aszThis.Kill();
	aszOther.Kill();
	return psMoved != NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The plain name of the signal onto paszNames, empty if it has none or, without
// bBuses, if it's a bit of a bus.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::AddPlainName(const char* szName, bool bBuses, CArrayChars* paszNames)
{
	CChars	szPlain;
	int32	iBit;

	szPlain.Init();
	if (IsKicadSchemUnnamed(szName) || (!bBuses && GetKicadSchemBusBit(szName, &szPlain, &iBit)))
	{
		szPlain.Clear();
	}
	else
	{
		GetKicadSchemPlainName(szName, &szPlain);
	}
	paszNames->Add(szPlain.Text());
	szPlain.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A signal of a board on a pin its symbol calls N.C.  It matters if the board
// needs it driven, and is told of already if the symbol has it on another pin
// (see CheckMoved).
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::CheckOpen(size uiFirst, size uiNumJoins, SKicadSchemJoin* psJoin)
{
	CArrayChars	aszNames;
	CChars		szText;
	size		i;

	if (!IsKicadSchemUnnamed(psJoin->sPin.pcPin->GetName()) || (GetSignal(psJoin->pcOtherNet) == NULL) || !NeedsDriving(psJoin->sPin.uiNet))
	{
		return;
	}
	aszNames.Init();
	for (i = 0; i < uiNumJoins; i++)
	{
		AddPlainName(mpcDesign->GetJoin(uiFirst + i)->sPin.pcPin->GetName(), true, &aszNames);
	}
	AddPlainName(psJoin->pcOtherNet->GetName(), true, &aszNames);
	if (aszNames.GetIndex(aszNames.GetText(uiNumJoins)) == uiNumJoins)
	{
		szText.Init("the board needs ");
		szText.Append(psJoin->pcOtherNet->GetName());
		szText.Append(" here, and the symbol calls the pin N.C.");
		mpcFaults->Add(KSF_SignalOpen, mpcDesign, &psJoin->sPin, szText.Text());
		szText.Kill();
	}
	aszNames.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the net has chips' inputs on it and nothing else.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemNameCheck::NeedsDriving(size uiNet)
{
	SKicadSchemDesignPin*	psPin;
	size					i;

	for (i = 0; i < mpcDesign->GetNet(uiNet)->uiNumPins; i++)
	{
		psPin = mpcDesign->GetNetPin(uiNet, i);
		if ((psPin->ePart != KSP_Nothing) && ((psPin->ePart != KSP_Chip) || (psPin->pcPin->GetType() != KSPT_Input)))
		{
			return false;
		}
	}
	return mpcDesign->GetNet(uiNet)->uiNumPins > 0;
}


//////////////////////////////////////////////////////////////////////////
//
// The pins that are a ground on the other side and are left open on this one, if
// it joins any of the other side's grounds: one fault, at the first of them.  If
// it joins none the other side has no ground, which is told of as that (see
// CKicadSchemSupplyCheck).
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::CheckGrounds(size uiFirst, size uiNumJoins)
{
	SKicadSchemJoin*	psJoin;
	SKicadSchemJoin*	psOpen;
	CChars				szText;
	size				uiNumGrounds;
	size				uiNumOpen;
	size				i;

	psOpen = NULL;
	uiNumGrounds = 0;
	uiNumOpen = 0;
	for (i = 0; i < uiNumJoins; i++)
	{
		psJoin = mpcDesign->GetJoin(uiFirst + i);
		if ((psJoin->pcOtherNet != NULL) && IsKicadSchemGroundLabel(psJoin->pcOtherNet->GetName()))
		{
			uiNumGrounds++;
			if (psJoin->sPin.pcNet->NumPins() < 2)
			{
				uiNumOpen++;
				psOpen = (psOpen == NULL) ? psJoin : psOpen;
			}
		}
	}
	if ((psOpen != NULL) && (uiNumOpen < uiNumGrounds))
	{
		szText.Init("the other board has a ground here, and nothing is joined to it, ");
		szText.Append(uiNumOpen);
		szText.Append(" of its ");
		szText.Append(uiNumGrounds);
		szText.Append(" ground pins");
		mpcFaults->Add(KSF_GroundOpen, mpcDesign, &psOpen->sPin, szText.Text());
		szText.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The nets that resistors and chips carry bits between.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::FollowBits(void)
{
	CArrayTemplate<SKicadSchemDesignPin>	asChipPins;
	CArrayTemplate<SKicadSchemCarryPin>		asPins;
	SKicadSchemDesignResistor*				psResistor;
	SKicadSchemDesignPin*					psPin;
	SKicadSchemCarryPin*					psCarry;
	const char*								sz;
	CChars									szPlain;
	size									i;
	size									j;

	for (i = 0; i < mpcDesign->NumResistors(); i++)
	{
		psResistor = mpcDesign->GetResistor(i);
		if (!psResistor->bBussed && !IsSupplyNet(psResistor->auiNets[0]) && !IsSupplyNet(psResistor->auiNets[1]))
		{
			AddCarry(psResistor->auiNets[0], psResistor->auiNets[1], psResistor->uiPlace, false);
		}
	}

	asChipPins.Init();
	for (i = 0; i < mpcDesign->NumNets(); i++)
	{
		for (j = 0; (j < mpcDesign->GetNet(i)->uiNumPins) && !IsSupplyNet(i); j++)
		{
			psPin = mpcDesign->GetNetPin(i, j);
			if (psPin->ePart == KSP_Chip)
			{
				asChipPins.Add(psPin);
			}
		}
	}
	asChipPins.QuickSort(CompareKicadSchemPinSymbols);

	szPlain.Init();
	asPins.Init();
	for (i = 0; i < asChipPins.NumElements(); i++)
	{
		psPin = asChipPins.Get(i);
		szPlain.Set(psPin->pcPin->GetName());
		szPlain.Replace("_", "");
		szPlain.Replace("{", "");
		szPlain.Replace("}", "");
		sz = szPlain.Text();
		for (j = 0; IsKicadSchemDigit(sz[j]); j++)
		{
		}
		psCarry = asPins.Add();
		psCarry->psPin = psPin;
		psCarry->szGroup.Init(sz, 0, j);
		psCarry->cLetter = sz[j];
		psCarry->iBit = -1;
		if ((sz[j] != '\0') && IsKicadSchemDigit(sz[j + 1]))
		{
			psCarry->iBit = atoi(&sz[j + 1]);
			for (j++; IsKicadSchemDigit(sz[j]); j++)
			{
			}
		}
		else if (sz[j] != '\0')
		{
			j++;
		}
		if (sz[j] != '\0')
		{
			//It's another pin, "1DIR" or "A3/CE".
			psCarry->cLetter = '\0';
		}
		if ((i + 1 == asChipPins.NumElements()) || (CompareKicadSchemPinSymbols(psPin, asChipPins.Get(i + 1)) != 0))
		{
			FollowChip(&asPins);
			for (j = 0; j < asPins.NumElements(); j++)
			{
				asPins.Get(j)->szGroup.Kill();
			}
			asPins.ReInit();
		}
	}
	asPins.Kill();
	szPlain.Kill();
	asChipPins.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemNameCheck::IsSupplyNet(size uiNet) { return mpcSupplies->IsGround(uiNet) || mpcSupplies->IsSupply(uiNet); }


//////////////////////////////////////////////////////////////////////////
//
// What the chip's pins carry to each other.  One with more Ys than As decodes
// them.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::FollowChip(CArrayTemplate<SKicadSchemCarryPin>* pasPins)
{
	SKicadSchemCarryPin*	psPin1;
	SKicadSchemCarryPin*	psPin2;
	SKicadSchemCarryPin*	psPin3;
	int32					iNumYs;
	size					i;
	size					j;
	size					k;

	iNumYs = 0;
	for (i = 0; i < pasPins->NumElements(); i++)
	{
		iNumYs += (pasPins->Get(i)->cLetter == 'Y') ? 1 : ((pasPins->Get(i)->cLetter == 'A') ? -1 : 0);
	}
	for (i = 0; i < pasPins->NumElements(); i++)
	{
		psPin1 = pasPins->Get(i);
		for (j = 0; j < pasPins->NumElements(); j++)
		{
			psPin2 = pasPins->Get(j);
			if (!psPin1->szGroup.Equals(psPin2->szGroup))
			{
				continue;
			}
			if (IsKicadSchemBuffered(psPin1, psPin2) && ((psPin2->cLetter == 'B') || (iNumYs <= 0)))
			{
				AddCarry(psPin1->psPin->uiNet, psPin2->psPin->uiNet, psPin1->psPin->uiPlace, false);
			}
			else if ((psPin1->cLetter == 'D') && (psPin2->cLetter == 'Q') && (psPin1->iBit == psPin2->iBit) && (psPin1->iBit >= 0))
			{
				AddCarry(psPin1->psPin->uiNet, psPin2->psPin->uiNet, psPin1->psPin->uiPlace, true);
			}
			else if (IsKicadSchemMultiplexed(psPin1, psPin2))
			{
				AddCarry(psPin1->psPin->uiNet, psPin2->psPin->uiNet, psPin1->psPin->uiPlace, true);
				for (k = i + 1; k < pasPins->NumElements(); k++)
				{
					psPin3 = pasPins->Get(k);
					if (psPin1->szGroup.Equals(psPin3->szGroup) && (psPin1->cLetter == psPin3->cLetter) && IsKicadSchemMultiplexed(psPin3, psPin2))
					{
						AddCarry(psPin1->psPin->uiNet, psPin3->psPin->uiNet, psPin1->psPin->uiPlace, true);
					}
				}
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::AddCarry(size uiNet1, size uiNet2, size uiPlace, bool bThrough)
{
	SKicadSchemCarry*	psCarry;

	psCarry = masCarries.Add();
	psCarry->auiNets[0] = uiNet1;
	psCarry->auiNets[1] = uiNet2;
	psCarry->uiPlace = uiPlace;
	psCarry->bThrough = bThrough;
}


//////////////////////////////////////////////////////////////////////////
//
// The place's nets that are named as bits of buses, and the bits that are the
// same there: that a resistor or a buffer on the place, or on what's drawn on it,
// carries to each other.  Another board's, round the outside of it, aren't.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::FindLabels(size uiPlace)
{
	SKicadSchemBusLabel*	psLabel;
	SKicadSchemCarry*		psCarry;
	SKicadSchemPlace*		psPlace;
	size					uiNet;
	size					i;

	mcCarried.ReInit();
	mcCarried.AddNum(mpcDesign->NumNets());
	for (i = 0; i < masCarries.NumElements(); i++)
	{
		psCarry = masCarries.Get(i);
		if (!psCarry->bThrough && (GetPlaceThrough(uiPlace, psCarry->uiPlace) != ARRAY_ELEMENT_NOT_FOUND))
		{
			mcCarried.Join(psCarry->auiNets[0], psCarry->auiNets[1]);
		}
	}

	masLabels.ReInit();
	mauiFirsts.ReInit();
	psPlace = mpcDesign->GetPlace(uiPlace);
	for (i = 0; i < psPlace->psRead->cNetlist.NumNets(); i++)
	{
		uiNet = mpcDesign->FindNet(uiPlace, psPlace->psRead->cNetlist.GetNet(i));
		psLabel = IsSupplyNet(uiNet) ? NULL : masLabels.Add();
		if (psLabel != NULL)
		{
			psLabel->uiGroup = mcCarried.Find(uiNet);
			if (FindBusLabel(psPlace->psRead->cNetlist.GetNet(i), psLabel))
			{
				while (mauiFirsts.NumElements() <= psLabel->uiBus)
				{
					mauiFirsts.Add(ARRAY_ELEMENT_NOT_FOUND);
				}
				if (mauiFirsts.GetValue(psLabel->uiBus) == ARRAY_ELEMENT_NOT_FOUND)
				{
					mauiFirsts.SetValue(psLabel->uiBus, i);
				}
				psLabel->uiFirst = mauiFirsts.GetValue(psLabel->uiBus);
			}
			else
			{
				masLabels.RemoveTail();
			}
		}
	}
	masLabels.QuickSort(CompareKicadSchemBusLabels);
	for (i = 1; i < masLabels.NumElements(); i++)
	{
		psLabel = masLabels.Get(i);
		if ((psLabel[-1].uiGroup == psLabel->uiGroup) && (psLabel[-1].uiBus == psLabel->uiBus) && (!psLabel[-1].bAlone || (psLabel[-1].iBit != psLabel->iBit)))
		{
			psLabel[-1].bAlone = false;
			psLabel->bAlone = false;
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The bus and bit that the net's name is of, into psLabel.  False if it isn't
// one.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemNameCheck::FindBusLabel(CKicadSchemNet* pcNet, SKicadSchemBusLabel* psLabel)
{
	CChars	szBus;
	size*	puiBus;
	bool	bBus;

	szBus.Init();
	bBus = (GetSignal(pcNet) != NULL) && GetKicadSchemBusBit(pcNet->GetName(), &szBus, &psLabel->iBit);
	if (bBus)
	{
		puiBus = mcBuses.Get(szBus.Text());
		if (puiBus == NULL)
		{
			puiBus = mcBuses.Put(szBus.Text());
			*puiBus = (size)mcBuses.NumElements();
		}
		psLabel->uiBus = *puiBus;
		psLabel->pcNet = pcNet;
		psLabel->bAlone = true;
	}
	szBus.Kill();
	return bBus;
}


//////////////////////////////////////////////////////////////////////////
//
// The first label of the group or, if it has none, of the next that has one.
//
//////////////////////////////////////////////////////////////////////////
size CKicadSchemNameCheck::FindLabel(size uiGroup)
{
	size	uiFirst;
	size	uiEnd;
	size	uiMiddle;

	uiFirst = 0;
	uiEnd = masLabels.NumElements();
	while (uiFirst < uiEnd)
	{
		uiMiddle = (uiFirst + uiEnd) / 2;
		if (masLabels.Get(uiMiddle)->uiGroup < uiGroup)
		{
			uiFirst = uiMiddle + 1;
		}
		else
		{
			uiEnd = uiMiddle;
		}
	}
	return uiFirst;
}


//////////////////////////////////////////////////////////////////////////
//
// The bits of one of the place's buses that are bits of another: those of one
// group, and those that a latch or a multiplexer carries from one group to
// another.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::FindBits(size uiPlace)
{
	SKicadSchemCarry*	psCarry;
	size				uiThrough;
	size				uiGroup1;
	size				uiGroup2;
	size				i;
	size				j;

	for (i = 0; i < masLabels.NumElements(); i++)
	{
		for (j = i + 1; (j < masLabels.NumElements()) && (masLabels.Get(j)->uiGroup == masLabels.Get(i)->uiGroup); j++)
		{
			AddBit(uiPlace, masLabels.Get(i), masLabels.Get(j), ARRAY_ELEMENT_NOT_FOUND, false);
		}
	}
	for (i = 0; i < masCarries.NumElements(); i++)
	{
		psCarry = masCarries.Get(i);
		uiThrough = GetPlaceThrough(uiPlace, psCarry->uiPlace);
		if (!psCarry->bThrough || (uiThrough == ARRAY_ELEMENT_NOT_FOUND))
		{
			continue;
		}
		uiGroup1 = mcCarried.Find(psCarry->auiNets[0]);
		uiGroup2 = mcCarried.Find(psCarry->auiNets[1]);
		for (j = FindLabel(uiGroup1); (j < masLabels.NumElements()) && (masLabels.Get(j)->uiGroup == uiGroup1); j++)
		{
			AddThroughBits(uiPlace, masLabels.Get(j), uiGroup2, uiThrough);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::AddThroughBits(size uiPlace, SKicadSchemBusLabel* psLabel, size uiGroup, size uiThrough)
{
	size	i;

	for (i = FindLabel(uiGroup); (i < masLabels.NumElements()) && (masLabels.Get(i)->uiGroup == uiGroup); i++)
	{
		AddBit(uiPlace, psLabel, masLabels.Get(i), uiThrough, false);
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::AddBit(size uiPlace, SKicadSchemBusLabel* psLabel1, SKicadSchemBusLabel* psLabel2, size uiThrough, bool bJoin)
{
	SKicadSchemBusBit*		psBit;
	SKicadSchemBusLabel*	psSwap;

	if (!psLabel1->bAlone || !psLabel2->bAlone || (!bJoin && (psLabel1->uiBus == psLabel2->uiBus)))
	{
		return;
	}
	if (!bJoin && (psLabel1->uiFirst > psLabel2->uiFirst))
	{
		psSwap = psLabel1;
		psLabel1 = psLabel2;
		psLabel2 = psSwap;
	}
	psBit = masBits.Add();
	psBit->uiPlace = uiPlace;
	psBit->bJoin = bJoin;
	psBit->auiBuses[0] = psLabel1->uiBus;
	psBit->auiBuses[1] = psLabel2->uiBus;
	psBit->uiThrough = uiThrough;
	psBit->aiBits[0] = psLabel1->iBit;
	psBit->aiBits[1] = psLabel2->iBit;
	psBit->apcNets[0] = psLabel1->pcNet;
	psBit->apcNets[1] = psLabel2->pcNet;
}


//////////////////////////////////////////////////////////////////////////
//
// The bits of a place's buses that are bits of the buses of a board joined to
// it.  A plug's are found from its first side.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::FindJoinBits(void)
{
	SKicadSchemJoin*	psJoin;
	SKicadSchemBusLabel	sLabel;
	SKicadSchemBusLabel	sOther;
	size				i;

	for (i = 0; i < mpcDesign->NumJoins(); i++)
	{
		psJoin = mpcDesign->GetJoin(i);
		if ((!IsPlug(psJoin) || (psJoin->sPin.uiPlace < psJoin->uiOther)) && !IsSupplyNet(psJoin->sPin.uiNet) && FindBusLabel(psJoin->sPin.pcNet, &sLabel) && FindBusLabel(psJoin->pcOtherNet, &sOther))
		{
			AddBit(psJoin->sPin.uiPlace, &sLabel, &sOther, psJoin->uiOther, true);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The place on uiPlace that the chip's place is, or is under; uiPlace itself if
// the chip is there, and ARRAY_ELEMENT_NOT_FOUND if it's elsewhere.
//
//////////////////////////////////////////////////////////////////////////
size CKicadSchemNameCheck::GetPlaceThrough(size uiPlace, size uiChipPlace)
{
	while ((uiChipPlace != ARRAY_ELEMENT_NOT_FOUND) && (uiChipPlace != uiPlace) && (mpcDesign->GetPlace(uiChipPlace)->uiParent != uiPlace))
	{
		uiChipPlace = mpcDesign->GetPlace(uiChipPlace)->uiParent;
	}
	return uiChipPlace;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::FindRelations(void)
{
	SKicadSchemBusRelation*	psRelation;
	size					i;

	masBits.QuickSort(CompareKicadSchemBusBits);
	psRelation = NULL;
	for (i = 0; i < masBits.NumElements(); i++)
	{
		if ((i == 0) || (CompareKicadSchemBusRelations(masBits.Get(i - 1), masBits.Get(i)) != 0))
		{
			psRelation = masRelations.Add();
			psRelation->uiFirst = i;
			psRelation->uiNumBits = 0;
		}
		psRelation->uiNumBits++;
	}
	for (i = 0; i < masRelations.NumElements(); i++)
	{
		FindOrder(masRelations.Get(i));
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::FindOrder(SKicadSchemBusRelation* psRelation)
{
	CArrayTemplate<int32>	aiFirsts;
	CArrayTemplate<int32>	aiSeconds;
	SKicadSchemBusBit*		psBit;
	int32					iOffset;
	size					uiNumOffset;
	size					uiNum;
	size					i;
	size					j;
	bool					bTurned;
	bool					bSwapped;

	psRelation->eOrder = KSBO_Unknown;
	psRelation->iOffset = 0;
	aiFirsts.Init();
	aiSeconds.Init();
	for (i = 0; i < psRelation->uiNumBits; i++)
	{
		psBit = masBits.Get(psRelation->uiFirst + i);
		if ((i == 0) || (psBit->aiBits[0] != psBit[-1].aiBits[0]) || (psBit->aiBits[1] != psBit[-1].aiBits[1]))
		{
			aiFirsts.Add(&psBit->aiBits[0]);
			aiSeconds.Add(&psBit->aiBits[1]);
		}
	}

	bTurned = aiFirsts.NumElements() >= KICAD_SCHEM_LEAST_BUS_BITS;
	bSwapped = bTurned;
	uiNumOffset = 0;
	for (i = 0; bSwapped && (i < aiFirsts.NumElements()); i++)
	{
		iOffset = *aiSeconds.Get(i) - *aiFirsts.Get(i);
		uiNum = 0;
		for (j = 0; j < aiFirsts.NumElements(); j++)
		{
			//One bit that is two of the other's isn't a bus's.
			bSwapped &= (i == j) || ((*aiFirsts.Get(i) != *aiFirsts.Get(j)) && (*aiSeconds.Get(i) != *aiSeconds.Get(j)));
			uiNum += (*aiSeconds.Get(j) - *aiFirsts.Get(j) == iOffset) ? 1 : 0;
		}
		bTurned &= *aiFirsts.Get(i) + *aiSeconds.Get(i) == *aiFirsts.Get(0) + *aiSeconds.Get(0);
		if (uiNum > uiNumOffset)
		{
			uiNumOffset = uiNum;
			psRelation->iOffset = iOffset;
		}
	}
	if (bSwapped && (uiNumOffset == aiFirsts.NumElements()))
	{
		psRelation->eOrder = KSBO_Straight;
	}
	else if (bSwapped && bTurned)
	{
		psRelation->eOrder = KSBO_Turned;
	}
	else if (bSwapped && (uiNumOffset * 2 >= aiFirsts.NumElements()))
	{
		for (i = 0; i < aiFirsts.NumElements(); i++)
		{
			//Each of the second bus's bits is one that the first has too.
			uiNum = 0;
			for (j = 0; j < aiFirsts.NumElements(); j++)
			{
				uiNum += (*aiFirsts.Get(j) == *aiSeconds.Get(i) - psRelation->iOffset) ? 1 : 0;
			}
			bSwapped &= uiNum == 1;
		}
		psRelation->eOrder = bSwapped ? KSBO_Swapped : KSBO_Unknown;
	}
	aiSeconds.Kill();
	aiFirsts.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The relations are in the order that CompareKicadSchemBusRelations has, so a
// bus already told of isn't again for what it goes through.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::CheckBuses(void)
{
	SKicadSchemBusRelation*	psRelation;
	SKicadSchemBusBit*		psBit;
	SKicadSchemBusBit*		psTold;
	size					i;
	size					j;
	bool					bFault;

	for (i = 0; i < masRelations.NumElements(); i++)
	{
		psRelation = masRelations.Get(i);
		psRelation->bFault = false;
		if ((psRelation->eOrder != KSBO_Turned) && (psRelation->eOrder != KSBO_Swapped))
		{
			continue;
		}
		psBit = masBits.Get(psRelation->uiFirst);
		bFault = psBit->bJoin ? IsAloneTurned(psRelation) : IsBetweenOutsides(psRelation);
		for (j = 0; (j < i) && bFault && !psBit->bJoin && (psBit->uiThrough != ARRAY_ELEMENT_NOT_FOUND); j++)
		{
			psTold = GetFirstBit(j);
			if (masRelations.Get(j)->bFault && (psTold->uiThrough == ARRAY_ELEMENT_NOT_FOUND) && (psTold->uiPlace == psBit->uiPlace))
			{
				bFault = (psTold->auiBuses[0] != psBit->auiBuses[0]) && (psTold->auiBuses[0] != psBit->auiBuses[1]) && (psTold->auiBuses[1] != psBit->auiBuses[0]) && (psTold->auiBuses[1] != psBit->auiBuses[1]);
			}
		}
		psRelation->bFault = bFault;
		if (bFault)
		{
			AddOrderFault(psRelation);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The first of the relation's bits.
//
//////////////////////////////////////////////////////////////////////////
SKicadSchemBusBit* CKicadSchemNameCheck::GetFirstBit(size uiRelation) { return masBits.Get(masRelations.Get(uiRelation)->uiFirst); }


//////////////////////////////////////////////////////////////////////////
//
// Whether the relation's two buses both reach another board.  One that doesn't is
// between two others, and may be turned round if it's turned back: it's a fault
// only if it's the right way round to another.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemNameCheck::IsBetweenOutsides(SKicadSchemBusRelation* psRelation)
{
	SKicadSchemBusBit*	psBit;
	SKicadSchemBusBit*	psOther;
	size				uiBus;
	size				i;
	size				j;
	bool				bStraight;

	psBit = masBits.Get(psRelation->uiFirst);
	for (i = 0; i < 2; i++)
	{
		uiBus = psBit->auiBuses[i];
		if (ReachesOut(psRelation, i))
		{
			continue;
		}
		bStraight = false;
		for (j = 0; j < masRelations.NumElements(); j++)
		{
			psOther = GetFirstBit(j);
			bStraight |= !psOther->bJoin && (masRelations.Get(j)->eOrder == KSBO_Straight) && (psOther->uiPlace == psBit->uiPlace) && ((psOther->auiBuses[0] == uiBus) || (psOther->auiBuses[1] == uiBus));
		}
		if (!bStraight)
		{
			return false;
		}
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the relation's bus uiBus (its first or second) reaches another board:
// a net of it is on a connector, or on a board's symbol.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemNameCheck::ReachesOut(SKicadSchemBusRelation* psRelation, size uiBus)
{
	SKicadSchemBusBit*		psBit;
	SKicadSchemDesignPin*	psPin;
	SKicadSchemJoin*		psJoin;
	CKicadSchemNet*			pcNet;
	size					uiNet;
	size					i;
	size					j;

	for (i = 0; i < psRelation->uiNumBits; i++)
	{
		psBit = masBits.Get(psRelation->uiFirst + i);
		pcNet = psBit->apcNets[uiBus];
		uiNet = mpcDesign->FindNet(psBit->uiPlace, pcNet);
		for (j = 0; j < mpcDesign->GetNet(uiNet)->uiNumPins; j++)
		{
			psPin = mpcDesign->GetNetPin(uiNet, j);
			if ((psPin->ePart == KSP_Outside) && (psPin->pcNet == pcNet) && (psPin->uiPlace == psBit->uiPlace))
			{
				return true;
			}
		}
		for (j = 0; j < mpcDesign->NumJoins(); j++)
		{
			psJoin = mpcDesign->GetJoin(j);
			if (((psJoin->sPin.uiPlace == psBit->uiPlace) && (psJoin->sPin.pcNet == pcNet)) || ((psJoin->uiOther == psBit->uiPlace) && (psJoin->pcOtherNet == pcNet)))
			{
				return true;
			}
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether a bus is out of order between two boards that have another the right
// way round, and it doesn't come back from there as another of the first's: one
// that does is checked where it comes back.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemNameCheck::IsAloneTurned(SKicadSchemBusRelation* psRelation)
{
	SKicadSchemBusBit*	psBit;
	SKicadSchemBusBit*	psJoined;
	SKicadSchemBusBit*	psOther;
	size				uiReturned;
	size				i;
	size				j;
	bool				bStraight;

	psBit = masBits.Get(psRelation->uiFirst);
	bStraight = false;
	for (i = 0; i < masRelations.NumElements(); i++)
	{
		psJoined = GetFirstBit(i);
		if (!psJoined->bJoin || (psJoined->uiPlace != psBit->uiPlace) || (psJoined->uiThrough != psBit->uiThrough) || (psJoined->auiBuses[0] == psBit->auiBuses[0]))
		{
			continue;
		}
		bStraight |= masRelations.Get(i)->eOrder == KSBO_Straight;
		uiReturned = psJoined->auiBuses[0];
		for (j = 0; j < masRelations.NumElements(); j++)
		{
			psOther = GetFirstBit(j);
			if (!psOther->bJoin && (psOther->uiPlace == psBit->uiPlace) && (masRelations.Get(j)->eOrder != KSBO_Unknown) &&
				(((psOther->auiBuses[0] == psBit->auiBuses[0]) && (psOther->auiBuses[1] == uiReturned)) || ((psOther->auiBuses[1] == psBit->auiBuses[0]) && (psOther->auiBuses[0] == uiReturned))))
			{
				return false;
			}
		}
	}
	return bStraight;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the bit isn't where it is in a bus in order.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemNameCheck::IsOutOfPlace(SKicadSchemBusRelation* psRelation, SKicadSchemBusBit* psBit)
{
	SKicadSchemBusBit*	psLast;

	if (psRelation->eOrder == KSBO_Swapped)
	{
		return psBit->aiBits[1] - psBit->aiBits[0] != psRelation->iOffset;
	}
	//The middle one of an odd number is.
	psLast = masBits.Get(psRelation->uiFirst + psRelation->uiNumBits - 1);
	return psBit->aiBits[0] - masBits.Get(psRelation->uiFirst)->aiBits[0] != psBit->aiBits[1] - psLast->aiBits[1];
}


//////////////////////////////////////////////////////////////////////////
//
// Told of the symbol that carries the first bit that is out of its place.
//
//////////////////////////////////////////////////////////////////////////
void CKicadSchemNameCheck::AddOrderFault(SKicadSchemBusRelation* psRelation)
{
	SKicadSchemDesignPin	sPin;
	SKicadSchemBusBit*		psBit;
	CChars					szText;
	size					uiMore;
	size					i;
	bool					bFound;

	szText.Init();
	uiMore = 0;
	bFound = false;
	for (i = 0; i < psRelation->uiNumBits; i++)
	{
		psBit = masBits.Get(psRelation->uiFirst + i);
		if (!IsOutOfPlace(psRelation, psBit) || ((i > 0) && (psBit[-1].aiBits[0] == psBit->aiBits[0])))
		{
			continue;
		}
		if (bFound)
		{
			uiMore++;
			continue;
		}
		bFound = FindCarrier(psBit, &sPin);
		szText.Append(psBit->apcNets[0]->GetName());
		szText.Append(psBit->bJoin ? " is the other board's " : " comes back as ");
		szText.Append(psBit->apcNets[1]->GetName());
	}
	if (bFound)
	{
		szText.Append(", one of ");
		szText.Append(uiMore + 1);
		szText.Append(" bits of the bus that are out of order");
		mpcFaults->Add(KSF_BitsOutOfOrder, mpcDesign, &sPin, szText.Text());
	}
	szText.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The pin on the first net of the symbol that carries it to the second: a board
// that both are joined to, or the one it goes through, or a chip that has both.
// False if the net has no pin.
//
//////////////////////////////////////////////////////////////////////////
bool CKicadSchemNameCheck::FindCarrier(SKicadSchemBusBit* psBit, SKicadSchemDesignPin* psPin)
{
	SKicadSchemDesignPin*	psFirst;
	SKicadSchemDesignPin*	psSecond;
	size					uiBest;
	size					uiCarries;
	size					uiNet;
	size					i;
	size					j;

	uiBest = 0;
	for (i = 0; i < mpcDesign->NumJoins(); i++)
	{
		psFirst = &mpcDesign->GetJoin(i)->sPin;
		if ((psFirst->uiPlace != psBit->uiPlace) || (psFirst->pcNet != psBit->apcNets[0]))
		{
			continue;
		}
		uiCarries = (mpcDesign->GetJoin(i)->uiOther == psBit->uiThrough) ? 3 : 1;
		for (j = 0; j < mpcDesign->NumJoins(); j++)
		{
			psSecond = &mpcDesign->GetJoin(j)->sPin;
			uiCarries += ((psSecond->uiPlace == psFirst->uiPlace) && (psSecond->pcSymbol == psFirst->pcSymbol) && (psSecond->pcNet == psBit->apcNets[1])) ? 1 : 0;
		}
		if (uiCarries > uiBest)
		{
			uiBest = uiCarries;
			*psPin = *psFirst;
		}
	}
	uiNet = mpcDesign->FindNet(psBit->uiPlace, psBit->apcNets[0]);
	for (i = 0; i < mpcDesign->GetNet(uiNet)->uiNumPins; i++)
	{
		psFirst = mpcDesign->GetNetPin(uiNet, i);
		if ((psFirst->uiPlace != psBit->uiPlace) || (psFirst->pcNet != psBit->apcNets[0]))
		{
			continue;
		}
		uiCarries = ((psFirst->ePart == KSP_Chip) && (psBit->uiThrough == psBit->uiPlace)) ? 2 : 1;
		if (uiCarries > uiBest)
		{
			uiBest = uiCarries;
			*psPin = *psFirst;
		}
	}
	return uiBest > 0;
}

