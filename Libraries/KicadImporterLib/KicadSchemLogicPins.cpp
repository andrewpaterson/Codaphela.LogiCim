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
#include "KicadSchemLogicPins.h"


//Which Logicim flip flop port a KiCad flip flop pin is, by its letters.
struct SKicadSchemFlipFlopPin
{
	const char*		szLetters;
	bool			bNegated;
	const char*		szPortName;
};


//The flip flop pins, by their letters and whether they're drawn negated.
static SKicadSchemFlipFlopPin gasKicadSchemFlipFlopPins[] =
{
	{ "CP", false, "CP" }, { "CLK", false, "CP" }, { "C", false, "CP" },
	{ "SD", true, "SD" }, { "S", true, "SD" }, { "PRE", true, "SD" }, { "SET", true, "SD" },
	{ "D", false, "D" },
	{ "RD", true, "RD" }, { "R", true, "RD" }, { "CLR", true, "RD" }, { "RESET", true, "RD" },
	{ "Q", false, "Q" },
	{ "Q", true, "QB" },
};


//A name a pin's label goes by in some symbols, and the label.
struct SKicadSchemPinLabelAlias
{
	const char*		szLabel;
	const char*		szAlias;
};


//A 74F283's carries; a 74LVC543's latch and output enables named by the side they're of: LEA latches the A side's data on
//its way to B, OEA lets the A side be driven, from B; a W65C816's active low pins, which are named with a B; a
//CD74HCT40105's three state control; and an SD card's DAT3, which also tells that there's a card.
static SKicadSchemPinLabelAlias gasKicadSchemPinLabelAliases[] =
{
	{ "C0", "CIN" },	{ "C4", "COUT" },
	{ "LEA", "LEAB" },	{ "LEB", "LEBA" },	{ "OEA", "OEBA" },	{ "OEB", "OEAB" },
	{ "RES", "RESB" },	{ "NMI", "NMIB" },	{ "IRQ", "IRQB" },	{ "ABORT", "ABORTB" },	{ "VP", "VPB" },	{ "ML", "MLB" },	{ "RW", "RWB" },
	{ "EN(TSC)", "OE" },
	{ "CD/DAT3", "DAT3" },
	{ "CLK/IN", "IN0" },	{ "IN3/PD", "IN3" },	{ "IN9/OE", "IN9" },
	{ "I/O0", "IO0" },	{ "I/O1", "IO1" },	{ "I/O2", "IO2" },	{ "I/O3", "IO3" },	{ "I/O4", "IO4" },	{ "I/O5", "IO5" },	{ "I/O6", "IO6" },	{ "I/O7", "IO7" },
};


//////////////////////////////////////////////////////////////////////////
//
// The parts of a pin's name: the gate number it starts with and the
// letters after it, and whether it's negated (~{...}).
//
//////////////////////////////////////////////////////////////////////////
void SplitKicadSchemLogicPinName(const char* szName, CChars* pszIndex, CChars* pszLetters, bool* pbNegated)
{
	CChars	szName2;
	size	i;

	szName2.Init(szName);
	*pbNegated = false;
	if (szName2.StartsWith("~{"))
	{
		*pbNegated = true;
		szName2.RemoveFromStart(2);
		if (szName2.EndsWith("}"))
		{
			szName2.RemoveFromEnd(1);
		}
	}
	else if (szName2.StartsWith("~") && (szName2.Length() > 1))
	{
		*pbNegated = true;
		szName2.RemoveFromStart(1);
	}

	for (i = 0; i < szName2.Length(); i++)
	{
		if ((szName2.GetChar(i) < '0') || (szName2.GetChar(i) > '9'))
		{
			break;
		}
	}
	pszIndex->Init(szName2.Text(), 0, i);
	pszLetters->Init(szName2.Text(), i);
	pszLetters->UpperCase();
	szName2.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The pin types a gate's output can have.
//
//////////////////////////////////////////////////////////////////////////
bool IsKicadSchemOutputPinType(EKicadSchemPinType eType)
{
	return (eType == KSPT_Output) || (eType == KSPT_TriState) || (eType == KSPT_OpenCollector) || (eType == KSPT_OpenEmitter);
}


//////////////////////////////////////////////////////////////////////////
//
// The pin types that can drive their net both high and low.
//
//////////////////////////////////////////////////////////////////////////
bool IsKicadSchemDrivingPinType(EKicadSchemPinType eType)
{
	return (eType == KSPT_Output) || (eType == KSPT_TriState) || (eType == KSPT_Bidirectional);
}


//////////////////////////////////////////////////////////////////////////
//
// The Logicim flip flop port for the pin, or NULL.
//
//////////////////////////////////////////////////////////////////////////
const char* GetKicadSchemFlipFlopPortName(CChars* pszLetters, bool bNegated)
{
	size	i;

	for (i = 0; i < sizeof(gasKicadSchemFlipFlopPins) / sizeof(SKicadSchemFlipFlopPin); i++)
	{
		if (pszLetters->Equals(gasKicadSchemFlipFlopPins[i].szLetters))
		{
			//Set and reset are active low however their pins are drawn.
			if ((gasKicadSchemFlipFlopPins[i].szPortName[0] == 'Q') && (gasKicadSchemFlipFlopPins[i].bNegated != bNegated))
			{
				continue;
			}
			return gasKicadSchemFlipFlopPins[i].szPortName;
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemLogicPins::Init(void)
{
	aszIndices.Init();
	asPins.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemLogicPins::Kill(void)
{
	size	i;

	for (i = 0; i < asPins.NumElements(); i++)
	{
		asPins.Get(i)->szLetters.Kill();
	}
	asPins.Kill();
	aszIndices.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The pin, in the gate number szIndex ("" for none), added if the part
// hasn't had it yet.
//
//////////////////////////////////////////////////////////////////////////
void SKicadSchemLogicPins::AddPin(CKicadSchemLibPin* pcPin, const char* szIndex, const char* szLetters, bool bNegated, SFloat64Vec2* psPosition)
{
	SKicadSchemLogicPin*	psPin;
	size					uiGroup;

	uiGroup = aszIndices.GetIndex(szIndex);
	if (uiGroup == ARRAY_ELEMENT_NOT_FOUND)
	{
		aszIndices.Add(szIndex);
		uiGroup = aszIndices.NumElements() - 1;
	}
	psPin = asPins.Add();
	psPin->pcPin = pcPin;
	psPin->uiGroup = uiGroup;
	psPin->szLetters.Init(szLetters);
	psPin->bNegated = bNegated;
	psPin->sPosition = *psPosition;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
size SKicadSchemLogicPins::NumPins(void) const
{
	return asPins.NumElements();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
SKicadSchemLogicPin* SKicadSchemLogicPins::GetPin(size uiIndex)
{
	return asPins.Get(uiIndex);
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the pin is a gate's output (Y) or one of a flip flop's (Q or
// QB).
//
//////////////////////////////////////////////////////////////////////////
bool IsKicadSchemLogicOutput(SKicadSchemLogicPin* psPin, EKicadSchemLogicFunction eFunction)
{
	if (eFunction == KSLF_DFlipFlop)
	{
		return GetKicadSchemFlipFlopPortName(&psPin->szLetters, psPin->bNegated)[0] == 'Q';
	}
	return psPin->szLetters.Equals("Y");
}


//////////////////////////////////////////////////////////////////////////
//
// Gives a gate's unnamed pins (KiCad's own 74xx symbols name their gates'
// pins "~") letters: the inputs A up in pin number order, and the output
// Y.  Nothing changes unless every pin is unnamed.
//
//////////////////////////////////////////////////////////////////////////
void NameUnnamedKicadSchemLogicPins(SKicadSchemLogicPins* psPins)
{
	size					i;
	size					j;
	size					k;
	SKicadSchemLogicPin*	psPin;
	CKicadSchemLibPin*		pcPin;
	CKicadSchemLibPin*		pcOther;

	if (psPins->NumPins() == 0)
	{
		return;
	}
	for (i = 0; i < psPins->NumPins(); i++)
	{
		psPin = psPins->GetPin(i);
		if (!psPin->szLetters.Empty() && !psPin->szLetters.Equals("~"))
		{
			return;
		}
	}

	for (i = 0; i < psPins->NumPins(); i++)
	{
		psPin = psPins->GetPin(i);
		pcPin = psPin->pcPin;
		if (IsKicadSchemOutputPinType(pcPin->GetType()))
		{
			psPin->szLetters.Set("Y");
			continue;
		}
		k = 0;
		for (j = 0; j < psPins->NumPins(); j++)
		{
			pcOther = psPins->GetPin(j)->pcPin;
			if ((j != i) && !IsKicadSchemOutputPinType(pcOther->GetType()) &&
				((atoi(pcOther->GetNumber()) < atoi(pcPin->GetNumber())) || ((atoi(pcOther->GetNumber()) == atoi(pcPin->GetNumber())) && (j < i))))
			{
				k++;
			}
		}
		psPin->szLetters.Kill();
		psPin->szLetters.Init();
		psPin->szLetters.Append((char)('A' + k));
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A KiCad pin's name as the label of the port it's on (see
// CLogicBlockView): its overbars ("~{OE}", "1~{OE}") taken out, and
// pbNegated whether it had any; a subscript ("~{CE}_{IN}") on the line; a
// sigma ("Σ1", a sum) is an S.
//
//////////////////////////////////////////////////////////////////////////
void GetKicadSchemPinLabel(const char* szName, CChars* pszLabel, bool* pbNegated)
{
	size	i;

	*pbNegated = false;
	for (i = 0; (szName != NULL) && (szName[i] != '\0'); i++)
	{
		if ((szName[i] == '~') && (szName[i + 1] == '{'))
		{
			*pbNegated = true;
			i++;
		}
		else if ((szName[i] == '_') && (szName[i + 1] == '{'))
		{
			i++;
		}
		else if (szName[i] == '}')
		{
		}
		else if (((unsigned char)szName[i] == 0xCE) && ((unsigned char)szName[i + 1] == 0xA3))
		{
			pszLabel->Append('S');
			i++;
		}
		else
		{
			pszLabel->Append(szName[i]);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The other names a pin's label goes by, from the list of them; a memory's
// data ("DQ0") is "D0"; or a bus switch's channel letter after the name
// ("I0A", "YA", "EA") is the channel's number before it ("1I0", "1Y",
// "1E").  False if there's no other name.
//
//////////////////////////////////////////////////////////////////////////
bool GetKicadSchemPinLabelAlias(const char* szLabel, CChars* pszAlias)
{
	size	i;
	size	uiLength;
	char	cChannel;
	CChars	szName;

	for (i = 0; i < sizeof(gasKicadSchemPinLabelAliases) / sizeof(SKicadSchemPinLabelAlias); i++)
	{
		if (StringCompare(szLabel, gasKicadSchemPinLabelAliases[i].szLabel) == 0)
		{
			pszAlias->Set(gasKicadSchemPinLabelAliases[i].szAlias);
			return true;
		}
	}
	if ((szLabel[0] == 'D') && (szLabel[1] == 'Q') && (szLabel[2] >= '0') && (szLabel[2] <= '9'))
	{
		pszAlias->Clear();
		pszAlias->Append('D');
		pszAlias->Append(&szLabel[2]);
		return true;
	}
	uiLength = StrLen(szLabel);
	if ((uiLength >= 2) && ((szLabel[0] == 'I') || (szLabel[0] == 'Y') || (szLabel[0] == 'E')))
	{
		cChannel = szLabel[uiLength - 1];
		if ((cChannel >= 'A') && (cChannel <= 'D'))
		{
			szName.Init(szLabel, 0, uiLength - 1);
			pszAlias->Kill();
			pszAlias->Init();
			pszAlias->Append((int32)(cChannel - 'A' + 1));
			pszAlias->Append(szName.Text());
			szName.Kill();
			return true;
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// The label a pin would have in a symbol whose bits were numbered from 0,
// "A0" for "A1", if the library symbol numbers them from 1: it has no pin
// labelled "A0", nor by another name for it ("CLK/IN" is "IN0").  pszFirst
// is the first's label.  False for a label with no
// number at its end, or in a symbol that numbers them from 0.
//
//////////////////////////////////////////////////////////////////////////
bool GetKicadSchemZeroBasedLabel(CKicadSchemLibSymbol* pcLibSymbol, const char* szLabel, CChars* pszZeroBased, CChars* pszFirst)
{
	size	i;
	size	uiDigits;
	int		iBit;
	CChars	szOther;
	CChars	szAlias;
	bool	bNegated;
	bool	bFromZero;

	uiDigits = StrLen(szLabel);
	while ((uiDigits > 0) && (szLabel[uiDigits - 1] >= '0') && (szLabel[uiDigits - 1] <= '9'))
	{
		uiDigits--;
	}
	if ((uiDigits == 0) || (szLabel[uiDigits] == '\0') || (szLabel[uiDigits] == '0'))
	{
		return false;
	}
	iBit = atoi(&szLabel[uiDigits]);
	pszZeroBased->AppendSubString(szLabel, 0, uiDigits);
	pszFirst->Append(pszZeroBased);
	pszZeroBased->Append((int32)(iBit - 1));
	pszFirst->Append('0');

	bFromZero = false;
	for (i = 0; (i < pcLibSymbol->NumPins()) && !bFromZero; i++)
	{
		szOther.Init();
		GetKicadSchemPinLabel(pcLibSymbol->GetPin(i)->GetName(), &szOther, &bNegated);
		bFromZero = szOther.Equals(pszFirst);
		szAlias.Init();
		if (!bFromZero && GetKicadSchemPinLabelAlias(szOther.Text(), &szAlias))
		{
			bFromZero = szAlias.Equals(pszFirst);
		}
		szAlias.Kill();
		szOther.Kill();
	}
	return !bFromZero;
}

