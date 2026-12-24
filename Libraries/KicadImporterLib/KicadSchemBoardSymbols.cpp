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
#include "KicadSchemBoards.h"
#include "KicadSchemLogicFunction.h"
#include "KicadSchemSupplyNames.h"
#include "KicadSchemBoardSymbols.h"


//Amphenol's D-subminiature sockets, a serial port's, whose symbol's reference is a C.
#define KICAD_SCHEM_D_SUBMINIATURE_PART		"G17C"


//////////////////////////////////////////////////////////////////////////
//
// Whether the symbol is a connector (a "J"), as a board's edge connector
// is, or a part that is one whatever its reference.  A socket whose card is
// simulated is a chip.
//
//////////////////////////////////////////////////////////////////////////
bool IsKicadSchemConnector(CKicadSchemSymbol* pcSymbol)
{
	const char*	szReference;

	szReference = pcSymbol->GetReference();
	if (IsKicadSchemPartValue(pcSymbol->GetValue(), KICAD_SCHEM_D_SUBMINIATURE_PART))
	{
		return true;
	}
	if (GetKicadSchemChipKind(pcSymbol->GetValue()) != LBK_NumKinds)
	{
		return false;
	}
	return (szReference != NULL) && ((szReference[0] == 'J') || (szReference[0] == 'j')) && (szReference[1] >= '0') && (szReference[1] <= '9');
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the reference is a board's symbol's: B and a number, or B? of
// one not yet given a number.  Every board's symbol in the HCP65's
// libraries is so and nothing else is: it's how a board's symbol that
// doesn't name its schematic is known for one.
//
//////////////////////////////////////////////////////////////////////////
bool IsKicadSchemBoardReference(const char* szReference)
{
	const char*	sz;

	if (StrEmpty(szReference) || (szReference[0] != 'B') || (szReference[1] == '\0'))
	{
		return false;
	}
	if (StringCompare(&szReference[1], "?") == 0)
	{
		return true;
	}
	for (sz = &szReference[1]; *sz != '\0'; sz++)
	{
		if ((*sz < '0') || (*sz > '9'))
		{
			return false;
		}
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The field of a symbol as it's drawn, or else that of its library symbol.
// Either may be NULL, and NULL is returned if neither has it, or it's empty.
//
//////////////////////////////////////////////////////////////////////////
const char* GetKicadSchemField(CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol, const char* szName)
{
	const char*	szValue;

	szValue = (pcSymbol != NULL) ? pcSymbol->GetProperties()->GetValue(szName) : NULL;
	if (StrEmpty(szValue) && (pcLibSymbol != NULL))
	{
		szValue = pcLibSymbol->GetProperties()->GetValue(szName);
	}
	return StrEmpty(szValue) ? NULL : szValue;
}


//////////////////////////////////////////////////////////////////////////
//
// Adds the connector the symbol is to the board, with each of its unit's
// pins' numbers and where it's wired on the sheet.
//
//////////////////////////////////////////////////////////////////////////
CKicadSchemBoardConnector* AddKicadSchemBoardConnector(CKicadSchemFile* pcFile, CKicadSchemSymbol* pcSymbol, CKicadSchemLibSymbol* pcLibSymbol, CKicadSchemBoard* pcBoard)
{
	size						i;
	CKicadSchemBoardConnector*	pcConnector;
	CKicadSchemLibPin*			pcPin;
	SFloat64Vec2				sPlace;

	pcConnector = pcBoard->AddConnector(pcSymbol->GetReference(), pcSymbol->NumUnitPins(pcLibSymbol));
	for (i = 0; i < pcLibSymbol->NumPins(); i++)
	{
		pcPin = pcLibSymbol->GetPin(i);
		if (pcSymbol->IsUnitPin(pcPin) && pcFile->GetPinPosition(&sPlace, pcSymbol, pcPin))
		{
			pcConnector->AddPlace(pcPin->GetNumber(), &sPlace);
		}
	}
	return pcConnector;
}

