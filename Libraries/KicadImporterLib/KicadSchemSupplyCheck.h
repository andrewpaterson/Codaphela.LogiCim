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
#ifndef __KICAD_SCHEM_SUPPLY_CHECK_H__
#define __KICAD_SCHEM_SUPPLY_CHECK_H__
#include "BaseLib/ArrayTemplate.h"
#include "BaseLib/UnionFind.h"
#include "KicadSchemDesign.h"
#include "KicadSchemFaults.h"


//What a net's names say of its supply.
struct SKicadSchemNetSupply
{
	bool		bGround;
	bool		bVoltage;
	bool		bTwoVoltages;
	float32		fVoltage;
	float32		fOther;
	size		uiSources;  //The regulators whose outputs are on it.
	bool		bSupplied;  //On what's not known (a connector), a regulator or a transistor switch.
};


//The supplies of a design: whether each chip's supply and ground come from anywhere, and from one place.  A supply
//comes from a connector to what isn't known, a regulator's output or a transistor that switches it, and passes through
//ferrite beads, inductors, fuses, diodes and switches.
class CKicadSchemSupplyCheck
{
protected:
	CKicadSchemDesign*						mpcDesign;
	CKicadSchemFaults*						mpcFaults;
	CArrayTemplate<SKicadSchemNetSupply>	masSupplies;  //Each net's.
	CUnionFind								mcRails;  //Nets one supply is on.
	CArrayTemplate<bool>					mabSupplied;  //Each rail's, by its net in mcRails.
	CArrayTemplate<float32>					mafVoltages;  //Each rail's, NaN if its nets' names don't say, or disagree.

public:
	void	Init(CKicadSchemDesign* pcDesign, CKicadSchemFaults* pcFaults);
	void	Kill(void);
	void	Check(void);

	bool	IsGround(size uiNet);
	bool	IsSupply(size uiNet);
	bool	IsSupplied(size uiNet);
	float32	GetVoltage(size uiNet);

protected:
	void	FindSupplies(void);
	void	FindNames(size uiNet);
	void	FindSources(size uiNet);
	void	JoinRails(void);
	void	FindVoltages(void);
	void	CheckRails(void);
	void	CheckNet(size uiNet);
	void	AddFault(EKicadSchemFault eFault, SKicadSchemDesignPin* psPin, const char* szBefore, const char* szName, const char* szAfter);
};


bool	IsKicadSchemSupplyPin(SKicadSchemDesignPin* psPin);
bool	IsKicadSchemGroundPin(SKicadSchemDesignPin* psPin);
bool	IsKicadSchemSupplyOutput(SKicadSchemDesignPin* psPin);


#endif // __KICAD_SCHEM_SUPPLY_CHECK_H__

