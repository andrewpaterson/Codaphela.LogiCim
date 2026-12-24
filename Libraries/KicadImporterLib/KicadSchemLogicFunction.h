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
#ifndef __KICAD_SCHEM_LOGIC_FUNCTION_H__
#define __KICAD_SCHEM_LOGIC_FUNCTION_H__
#include "BaseLib/Chars.h"
#include "LogicimLib/LogicBlockView.h"


//What one gate of a 74 series logic part does.
enum EKicadSchemLogicFunction
{
	KSLF_None,
	KSLF_And,
	KSLF_Nand,
	KSLF_Or,
	KSLF_Nor,
	KSLF_Xor,
	KSLF_Xnor,
	KSLF_Buffer,
	KSLF_Inverter,
	KSLF_DFlipFlop
};


//The function of a 74 series part from its part number, as "SN74LVC1G08DBVR", "74HC00" or "Nexperia:74LVC74APW,118":
//"74", then the family's letters, then "1G", "2G" or "3G" for a small part, then the function's digits.  The family is
//as it's written, whether Logicim has propagation times for it or not (see IsKicadSchemLogicimFamily).  KSLF_None if it
//isn't a 74 series gate or flip flop Logicim has.  The part type is what follows the family: "04", "1G08".
EKicadSchemLogicFunction	ParseKicadSchemLogicFunction(const char* szPartNumber, CChars* pszFamily, CChars* pszPartType = NULL);
const char*					KicadSchemLogicFunctionName(EKicadSchemLogicFunction eFunction);

//The real 74 series part (see SLogic74Part) a part number is, as ParseKicadSchemLogicFunction reads it: "74", the
//family, then a type there's a row for ("574", "16373", "2G04").  A family of bus switches needs no "74"
//("QS3253S1G", see SLogic74BareFamily).  False if it isn't one.
bool						ParseKicadSchemLogic74Part(const char* szPartNumber, CChars* pszFamily, CChars* pszPartType);
bool						IsKicadSchemLogicimFamily(const char* szFamily);

//Whether a part number is an analog comparator's on the list of those simulated, as a MAX9010.
bool						IsKicadSchemComparatorPart(const char* szValue);

//An oscillator's frequency in hertz from its part number: "XLH735010.000000X" is 10MHz and "ASVK-32.768KHZ-LJT" 32.768kHz.
//A few have only a code for it, and a row of their own.  0 if it isn't one of the makes it knows.
float64						GetKicadSchemOscillatorFrequency(const char* szValue);

//The chip a part number is that Logicim has a view of its own for (see CChipBlockView), LBK_NumKinds if it isn't one.
ELogicBlockKind				GetKicadSchemChipKind(const char* szValue);

//Whether the pin, of that name, is one the chip's model doesn't have: a MAX232E's charge pump's, or a BQ4802LY's crystal's.
bool						IsKicadSchemUnmodelledPin(ELogicBlockKind eChip, const char* szName);


#endif // __KICAD_SCHEM_LOGIC_FUNCTION_H__

