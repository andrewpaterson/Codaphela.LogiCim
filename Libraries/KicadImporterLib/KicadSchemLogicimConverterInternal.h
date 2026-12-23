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
#ifndef __KICAD_SCHEM_LOGICIM_CONVERTER_INTERNAL_H__
#define __KICAD_SCHEM_LOGICIM_CONVERTER_INTERNAL_H__
#include <math.h>
#include "BaseLib/ArrayInt.h"
#include "BaseLib/ArrayTemplate.h"
#include "BaseLib/Float64Vec2.h"
#include "LogicimLib/AndGateView.h"
#include "LogicimLib/ValueView.h"


class CKicadSchemSymbol;
class CKicadSchemLibSymbol;


//Where a pin of a symbol or a sheet is: its side, and its position in KiCad's millimetres, Y up.
struct SKicadSchemPinPlace
{
	SFloat64Vec2	sPosition;
	EPinAlignment	eAlignment;
};


typedef CArrayTemplate<SKicadSchemPinPlace>	CArrayKicadSchemPinPlace;


//The helpers the files of KicadSchemLogicimConverter share.
ERotation	GetKicadSchemFacing(SFloat64Vec2* psFrom, SFloat64Vec2* psTo);
void		GetKicadSchemPinPositions(CArrayKicadSchemPinPlace* pasPlaces, CArrayInt* paiPositions, int32* paiSidePositions);


#endif // __KICAD_SCHEM_LOGICIM_CONVERTER_INTERNAL_H__
