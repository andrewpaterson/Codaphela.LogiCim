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
#include "BaseLib/ArrayTemplate.h"
#include "LogicimLib/ProjectFile.h"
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


//The marks on a schematic's faults, from the LogiCim file it was converted to.
struct SKicadSchemMarks
{
	CChars		szSchematic;
	CFaultMarks	cMarks;

	void	Init(SProjectFile* psFile);
	void	Kill(void);
};


typedef CArrayTemplate<SKicadSchemMarks>	CArrayKicadSchemMarks;


//The schematics a project's circuits were converted from, the machine it is if it has plugs, and the parts in its circuits
//that the faults of those are of.  GetMarksGone tells of the marks on parts and connector pins that a file, converted
//again, no longer has.
void	GetProjectSchematics(CCircuitViews* pcCircuits, CArrayChars* paszSchematics);
void	GetProjectMachine(CCircuitViews* pcCircuits, const char* szProject, CArrayKicadSchemMachine* pasMachines);
void	FindFolderSchematics(const char* szFolder, CArrayChars* paszSchematics, CArrayKicadSchemMachine* pasMachines, CArrayKicadSchemMarks* pasMarks);
void	KillKicadSchemMarks(CArrayKicadSchemMarks* pasMarks);
SProjectFile*	FindSchematicFile(CCircuitViews* pcCircuits, const char* szSchematic);
void	GetMarksGone(CCircuitViews* pcCircuits, SProjectFile* psFile, CArrayChars* paszGone);
bool	FindFaultPart(CCircuitViews* pcCircuits, const char* szProject, CCircuitView* pcTop, SKicadSchemFault* psFault, SKicadSchemFaultPlace* psPlace, SKicadSchemFaultPart* psPart);


#endif // __KICAD_SCHEM_FAULT_FINDER_H__

