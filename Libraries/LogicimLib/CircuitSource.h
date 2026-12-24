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
#ifndef __CIRCUIT_SOURCE_H__
#define __CIRCUIT_SOURCE_H__
#include "BaseLib/Chars.h"
#include "BaseLib/ArrayChars.h"
#include "BaseLib/ArrayTemplate.h"
#include "BaseLib/ArrayTemplatePtr.h"
#include "BaseLib/Float64Vec2.h"
#include "BaseLib/XMLWriter.h"
#include "BaseLib/Markup.h"


class CPinView;
class CCircuitView;


//One of a board's connectors ("J1"): how many pins it has, on a net or not, and each pin's number and where it's wired on
//the board's schematic, in the schematic's units, Y down, which is what numbers the pins of a board with several
//connectors.  The circuit's pin for one of its pins knows which it is (see CPinView::AddConnectorPin); a pin on a supply's
//net, or on no net, has none.  One on a supply's has the supply's name (GetSupply), as what the board is on may read it:
//a socket's pin that the board in it ties to 3.3V says there is one.
class CCircuitConnector
{
protected:
	CChars							mszReference;
	size							muiNumPins;
	CArrayChars						maszPlaceNumbers;  //Each pin's number,
	CArrayTemplate<SFloat64Vec2>	masPlaces;  //and where it's wired,
	CArrayChars						maszSupplies;  //and the supply it's on, empty for none.

public:
	void			Init(const char* szReference, size uiNumPins);
	void			Kill(void);

	void			AddPlace(const char* szNumber, SFloat64Vec2* psPlace, const char* szSupply = "");
	void			SetSupply(const char* szNumber, const char* szSupply);

	const char*		GetReference(void) const;
	size			NumPins(void) const;
	size			NumPlaces(void) const;
	const char*		GetPlaceNumber(size uiIndex);
	SFloat64Vec2*	GetPlace(size uiIndex);
	bool			HasPlace(const char* szNumber);
	const char*		GetSupply(const char* szNumber);

	void			SaveXML(CXMLWriter* pcWriter);
	bool			LoadXML(CMarkupTag* pcTag);
};


typedef CArrayTemplatePtr<CCircuitConnector>	CArrayCircuitConnectorPtr;


//What a file's main circuit was converted from: a schematic, by its full path, which is empty if it wasn't converted.
//iMadeWith is the version of the converter, and uiSchematic a hash of the schematic as it was, to tell when either has
//changed.  uiConverted is a hash of the circuits as they were converted (see CCircuitViews::HashConvertedCircuits), to
//tell when they've been edited.  bPinsPlaced says the circuit's pins are where a symbol of the board has them.
struct SCircuitSource
{
	CChars						szSchematic;
	int32						iMadeWith;
	uint64						uiSchematic;
	uint64						uiConverted;
	bool						bPinsPlaced;
	CArrayCircuitConnectorPtr	apcConnectors;

	void				Init(void);
	void				Kill(void);
	bool				IsEmpty(void);

	CCircuitConnector*	AddConnector(const char* szReference, size uiNumPins);
	CCircuitConnector*	GetConnector(const char* szReference);
	CCircuitConnector*	GetConnector(const char* szReference, size uiLength);

	void				SaveXML(CXMLWriter* pcWriter, const char* szFilename);
	bool				LoadXML(CMarkupTag* pcTag);
};


CPinView*	FindConnectorPin(CCircuitView* pcCircuit, const char* szReference, const char* szNumber);


#endif // __CIRCUIT_SOURCE_H__

