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
#ifndef __KICAD_SCHEM_FAULT_FINDER_H__
#define __KICAD_SCHEM_FAULT_FINDER_H__
#include "BaseLib/Chars.h"
#include "BaseLib/ArrayChars.h"
#include "KicadSchemDesign.h"
#include "KicadSchemFaults.h"


class CCircuitView;
class CCircuitViews;


//Where a fault's part is in a LogiCim project: in the circuit at szPath (see InstancePath.h) from pcFrom.
struct SKicadSchemFaultPart
{
	CCircuitView*	pcFrom;
	CChars			szPath;
	size			uiComponent;

	void	Init(void);
	void	Kill(void);
};


//The schematics a project's circuits were converted from, the machine it is if it has plugs, and the parts in its circuits
//that the faults of those are of.
void	GetProjectSchematics(CCircuitViews* pcCircuits, CArrayChars* paszSchematics);
void	GetProjectMachine(CCircuitViews* pcCircuits, const char* szProject, CArrayKicadSchemMachine* pasMachines);
void	FindFolderSchematics(const char* szFolder, CArrayChars* paszSchematics, CArrayKicadSchemMachine* pasMachines);
bool	FindFaultPart(CCircuitViews* pcCircuits, const char* szProject, CCircuitView* pcTop, SKicadSchemFault* psFault, SKicadSchemFaultPlace* psPlace, SKicadSchemFaultPart* psPart);


#endif // __KICAD_SCHEM_FAULT_FINDER_H__

