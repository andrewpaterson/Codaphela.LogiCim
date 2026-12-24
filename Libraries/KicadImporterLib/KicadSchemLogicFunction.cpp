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
#include <stdlib.h>
#include "BaseLib/StringHelper.h"
#include "LogicimLib/Logic74Parts.h"
#include "KicadSchemSupplyNames.h"
#include "KicadSchemLogicFunction.h"


//The families in Logicim's propagation times.
static const char* gaszKicadSchemLogicimFamilies[] = { "ABT", "AHC", "AHCT", "ALS", "ALVC", "CBT", "F", "FCT", "HC", "HCT", "LCX", "LS", "LSF", "LVC", "LVT", "LVX", "PI3B", "QS", "VCX", "VHC", "VHCT" };


//The analog comparators simulated (CAnalogComparator), by the start of their part numbers: each has the MAX9010's
//levels and 5ns delay, from its datasheet, until another part needs its own.
static const char* gaszKicadSchemComparatorParts[] = { "MAX9010" };


//A make of oscillator: how its part numbers start and where in them its frequency is, in MHz unless KHZ follows it; or,
//for a part whose number only has a code, that frequency.
struct SKicadSchemOscillatorPart
{
	const char*		szStart;
	size			uiFrequencyAt;
	float64			fFrequency;  //Hertz, 0 if the number has it.
};


static SKicadSchemOscillatorPart gasKicadSchemOscillatorParts[] =
{
	{ "XLH73",			6,	0 },
	{ "ASVK-",			5,	0 },
	{ "LFSPXO020733",	0,	1843200 },
};


struct SKicadSchemChipPart
{
	const char*			szStart;
	ELogicBlockKind		eKind;
};


static SKicadSchemChipPart gasKicadSchemChipParts[] =
{
	{ "W65C816S",	LBK_Processor },
	{ "LTC6903",	LBK_SerialOscillator },
	{ "ATF16V8",	LBK_ProgrammableLogic },
	{ "MAX232E",	LBK_LineTransceiver },
	{ "BQ4802LY",	LBK_RealTimeClock },
	{ "W65C22S",	LBK_ParallelInterface },
	{ "TL16C550D",	LBK_SerialInterface },
	{ "AS4C32M8SA",	LBK_SynchronousMemory },
	{ "SDK-9BNS",	LBK_SDCard },
	{ "503398-1892",	LBK_SDCard },
};


static const char* gaszKicadSchemLineTransceiverUnmodelled[] = { "C1+", "C1-", "C2+", "C2-", "VS+", "VS-" };
static const char* gaszKicadSchemRealTimeClockUnmodelled[] = { "X1", "X2", "VOUT", "~{WDO}", "WDI", "BC" };
static const char* gaszKicadSchemSDCardUnmodelled[] = { "CARD_DETECT_SW", "WRITE_PROTECT_SW", "TERMINAL_GND", "SHELL_GND_1", "SHELL_GND_2", "SHELL_GND_3", "SHELL_GND_4", "DETECT_SWITCH", "DETECT_LEVER" };


struct SKicadSchemLogicPartFunction
{
	const char*					szNumber;
	EKicadSchemLogicFunction	eFunction;
};


static SKicadSchemLogicPartFunction gasKicadSchemLogicPartFunctions[] =
{
	{ "00", KSLF_Nand },
	{ "02", KSLF_Nor },
	{ "04", KSLF_Inverter },
	{ "05", KSLF_Inverter },
	{ "06", KSLF_Inverter },
	{ "07", KSLF_Buffer },
	{ "08", KSLF_And },
	{ "09", KSLF_And },
	{ "10", KSLF_Nand },
	{ "11", KSLF_And },
	{ "14", KSLF_Inverter },
	{ "17", KSLF_Buffer },
	{ "20", KSLF_Nand },
	{ "21", KSLF_And },
	{ "27", KSLF_Nor },
	{ "30", KSLF_Nand },
	{ "32", KSLF_Or },
	{ "34", KSLF_Buffer },
	{ "74", KSLF_DFlipFlop },
	{ "86", KSLF_Xor },
	{ "132", KSLF_Nand },
	{ "266", KSLF_Xnor },
	{ "332", KSLF_Or },
	{ "7266", KSLF_Xnor },
};


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static bool IsKicadSchemUpper(char c)
{
	return (c >= 'A') && (c <= 'Z');
}


//////////////////////////////////////////////////////////////////////////
//
// A part number's family and type from uiStart, after its "74": the
// family's letters then the type's digits, with a small part's count before
// them ("1G08", "2T45").  The T of a small part with TTL inputs
// ("74VHC1GT32") is its family's: "VHCT" and "1G32".  The X of a crystal
// driver ("74LVC1GX04") is its type's.  The type is empty if there isn't one.
//
//////////////////////////////////////////////////////////////////////////
//noinspection DataClump: a part number and the two names it is taken apart into, which the callers use one at a time.
static void SplitKicadSchemPartNumber(const char* szPartNumber, size uiStart, CChars* pszFamily, CChars* pszPartType)
{
	size	uiEnd;
	size	uiTypeStart;
	size	uiDigits;

	uiEnd = uiStart;
	while (IsKicadSchemUpper(szPartNumber[uiEnd]))
	{
		uiEnd++;
	}
	pszFamily->Init(szPartNumber, uiStart, uiEnd);
	pszPartType->Init();

	uiTypeStart = uiEnd;
	if (IsKicadSchemDigit(szPartNumber[uiEnd]) && ((szPartNumber[uiEnd + 1] == 'G') || (szPartNumber[uiEnd + 1] == 'T')))
	{
		uiEnd += 2;
		if ((szPartNumber[uiEnd - 1] == 'G') && (szPartNumber[uiEnd] == 'T') && IsKicadSchemDigit(szPartNumber[uiEnd + 1]))
		{
			pszFamily->Append('T');
			pszPartType->AppendSubString(szPartNumber, uiTypeStart, uiEnd);
			uiEnd++;
			uiTypeStart = uiEnd;
		}
		else if ((szPartNumber[uiEnd] == 'X') && IsKicadSchemDigit(szPartNumber[uiEnd + 1]))
		{
			uiEnd++;
		}
	}
	uiDigits = uiEnd;
	while (IsKicadSchemDigit(szPartNumber[uiEnd]))
	{
		uiEnd++;
	}
	if (uiEnd == uiDigits)
	{
		pszPartType->Clear();
		return;
	}
	pszPartType->AppendSubString(szPartNumber, uiTypeStart, uiEnd);
}


//////////////////////////////////////////////////////////////////////////
//
// Tries each "74" in the part number that doesn't follow a digit.
//
//////////////////////////////////////////////////////////////////////////
EKicadSchemLogicFunction ParseKicadSchemLogicFunction(const char* szPartNumber, CChars* pszFamily, CChars* pszPartType)
{
	size						i;
	size						k;
	CChars						szFamily;
	CChars						szType;
	const char*					szNumber;
	EKicadSchemLogicFunction	eFunction;

	if (szPartNumber == NULL)
	{
		return KSLF_None;
	}

	eFunction = KSLF_None;
	for (i = 0; (szPartNumber[i] != '\0') && (eFunction == KSLF_None); i++)
	{
		if ((szPartNumber[i] != '7') || (szPartNumber[i + 1] != '4') || ((i > 0) && IsKicadSchemDigit(szPartNumber[i - 1])))
		{
			continue;
		}

		SplitKicadSchemPartNumber(szPartNumber, i + 2, &szFamily, &szType);
		szNumber = szType.Text();
		if ((szType.Length() > 2) && (szNumber[1] == 'G'))
		{
			szNumber = szType.Text(2);
		}
		for (k = 0; k < sizeof(gasKicadSchemLogicPartFunctions) / sizeof(SKicadSchemLogicPartFunction); k++)
		{
			if (StringCompare(szNumber, gasKicadSchemLogicPartFunctions[k].szNumber) == 0)
			{
				eFunction = gasKicadSchemLogicPartFunctions[k].eFunction;
				break;
			}
		}
		if ((eFunction != KSLF_None) && (pszFamily != NULL))
		{
			pszFamily->Set(&szFamily);
		}
		if ((eFunction != KSLF_None) && (pszPartType != NULL))
		{
			pszPartType->Kill();
			pszPartType->Init(&szType);
		}
		szType.Kill();
		szFamily.Kill();
	}
	return eFunction;
}


//////////////////////////////////////////////////////////////////////////
//
// Each "74", or family that needs none ("QS", see SLogic74BareFamily), in the
// part number followed by a type that has a 74 series part row.
//
//////////////////////////////////////////////////////////////////////////
bool ParseKicadSchemLogic74Part(const char* szPartNumber, CChars* pszFamily, CChars* pszPartType)
{
	size				i;
	size				uiType;
	SLogic74BareFamily*	psBare;
	CChars				szType;
	CChars				szFamily;
	SLogic74PartType	sType;
	bool				bFound;

	if (szPartNumber == NULL)
	{
		return false;
	}

	bFound = false;
	for (i = 0; (szPartNumber[i] != '\0') && !bFound; i++)
	{
		psBare = ((i == 0) || !IsKicadSchemUpper(szPartNumber[i - 1])) ? FindLogic74BareFamily(&szPartNumber[i]) : NULL;
		if ((psBare == NULL) && ((szPartNumber[i] != '7') || (szPartNumber[i + 1] != '4') || ((i > 0) && IsKicadSchemDigit(szPartNumber[i - 1]))))
		{
			continue;
		}

		uiType = i + ((psBare != NULL) ? StrLen(psBare->szFamily) : 2);
		SplitKicadSchemPartNumber(szPartNumber, uiType, &szFamily, &szType);
		bFound = FindLogic74Part(&sType, szType.Text());
		if (bFound)
		{
			pszFamily->Set((psBare != NULL) ? psBare->szFamily : szFamily.Text());
			pszPartType->Set(szType.Text());
		}
		szType.Kill();
		szFamily.Kill();
	}
	return bFound;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool IsKicadSchemLogicimFamily(const char* szFamily)
{
	return IsStringInList(szFamily, gaszKicadSchemLogicimFamilies, sizeof(gaszKicadSchemLogicimFamilies) / sizeof(const char*));
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* KicadSchemLogicFunctionName(EKicadSchemLogicFunction eFunction)
{
	switch (eFunction)
	{
	case KSLF_And:			return "And";
	case KSLF_Nand:			return "Nand";
	case KSLF_Or:			return "Or";
	case KSLF_Nor:			return "Nor";
	case KSLF_Xor:			return "Xor";
	case KSLF_Xnor:			return "Xnor";
	case KSLF_Buffer:		return "Buffer";
	case KSLF_Inverter:		return "Inverter";
	case KSLF_DFlipFlop:	return "D Flip Flop";
	default:				return "None";
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the value ("MAX9010EXT+T") is a comparator's on the list.
//
//////////////////////////////////////////////////////////////////////////
bool IsKicadSchemComparatorPart(const char* szValue)
{
	size	i;

	for (i = 0; (szValue != NULL) && (i < sizeof(gaszKicadSchemComparatorParts) / sizeof(const char*)); i++)
	{
		if (StringStartsWith(szValue, gaszKicadSchemComparatorParts[i]))
		{
			return true;
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
float64 GetKicadSchemOscillatorFrequency(const char* szValue)
{
	size						i;
	SKicadSchemOscillatorPart*	psPart;
	float64						fFrequency;
	char*						szUnits;

	for (i = 0; (szValue != NULL) && (i < sizeof(gasKicadSchemOscillatorParts) / sizeof(SKicadSchemOscillatorPart)); i++)
	{
		psPart = &gasKicadSchemOscillatorParts[i];
		if (!StringStartsWith(szValue, psPart->szStart))
		{
			continue;
		}
		if (psPart->fFrequency != 0)
		{
			return psPart->fFrequency;
		}
		if ((StrLen(szValue) <= psPart->uiFrequencyAt) || !IsKicadSchemDigit(szValue[psPart->uiFrequencyAt]))
		{
			return 0;
		}
		fFrequency = strtod(&szValue[psPart->uiFrequencyAt], &szUnits);
		return fFrequency * (StringStartsWith(szUnits, "KHZ") ? 1000.0 : 1000000.0);
	}
	return 0;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
ELogicBlockKind GetKicadSchemChipKind(const char* szValue)
{
	size	i;

	for (i = 0; (szValue != NULL) && (i < sizeof(gasKicadSchemChipParts) / sizeof(SKicadSchemChipPart)); i++)
	{
		if (StringStartsWith(szValue, gasKicadSchemChipParts[i].szStart))
		{
			return gasKicadSchemChipParts[i].eKind;
		}
	}
	return LBK_NumKinds;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool IsKicadSchemUnmodelledPin(ELogicBlockKind eChip, const char* szName)
{
	switch (eChip)
	{
	case LBK_LineTransceiver:
		return FindStringInListIgnoreCase(szName, gaszKicadSchemLineTransceiverUnmodelled, sizeof(gaszKicadSchemLineTransceiverUnmodelled) / sizeof(const char*)) != ARRAY_ELEMENT_NOT_FOUND;
	case LBK_RealTimeClock:
		return FindStringInListIgnoreCase(szName, gaszKicadSchemRealTimeClockUnmodelled, sizeof(gaszKicadSchemRealTimeClockUnmodelled) / sizeof(const char*)) != ARRAY_ELEMENT_NOT_FOUND;
	case LBK_SDCard:
		return FindStringInListIgnoreCase(szName, gaszKicadSchemSDCardUnmodelled, sizeof(gaszKicadSchemSDCardUnmodelled) / sizeof(const char*)) != ARRAY_ELEMENT_NOT_FOUND;
	default:
		return false;
	}
}
