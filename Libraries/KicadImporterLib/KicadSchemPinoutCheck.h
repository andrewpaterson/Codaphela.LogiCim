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
#ifndef __KICAD_SCHEM_PINOUT_CHECK_H__
#define __KICAD_SCHEM_PINOUT_CHECK_H__
#include "KicadSchemDesign.h"


class CKicadSchemFaults;
struct SPartDatasheet;


//The pins of each chip's and socket's symbol against its part's datasheet (see SPartDatasheet).  A symbol whose pin has
//another name than the datasheet's is a fault, told once for each part number a schematic has.  One whose part has no
//pinout here is listed instead (CKicadSchemFaults::AddNoPinout).
class CKicadSchemPinoutCheck
{
protected:
	CKicadSchemDesign*	mpcDesign;
	CKicadSchemFaults*	mpcFaults;

public:
	void	Init(CKicadSchemDesign* pcDesign, CKicadSchemFaults* pcFaults);
	void	Kill(void);
	void	Check(void);

protected:
	void	CheckPart(SKicadSchemDesignPin* psPins, size uiNumPins);
	bool	IsNeeded(SKicadSchemDesignPin* psPins, size uiNumPins);
	bool	IsPinRight(const SPartDatasheet* psDatasheet, SKicadSchemDesignPin* psPin, const char* szNames);
};


#endif // __KICAD_SCHEM_PINOUT_CHECK_H__

