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
#ifndef __KICAD_SCHEM_BOARD_FILES_H__
#define __KICAD_SCHEM_BOARD_FILES_H__
#include "BaseLib/Chars.h"
#include "BaseLib/ArrayChars.h"
#include "LogicimLib/ProjectFile.h"


class CCircuitViews;


//Raised whenever a schematic would be converted to other circuits than it was, so that the files converted before are
//known to be out of date (see SCircuitSource::iMadeWith).  TestKicadSchemImporterVersion fails until it is.
#define KICAD_SCHEM_IMPORTER_VERSION	2

//In a LogiCim file, what it was converted from (SCircuitSource).
#define KICAD_SCHEM_CONVERTED	"<Schematic file="

//A board's schematic is in a folder of the first name and its LogiCim file in one of the second beside it, in the same
//folders under it: "HCP65/Kicad/Computer/Audio/Audio Clock/Audio Clock.kicad_sch" is converted to
//"HCP65/LogiCim/Computer/Audio/Audio Clock/Audio Clock.xml".
#define KICAD_SCHEM_FOLDER			"Kicad"
#define KICAD_SCHEM_LOGICIM_FOLDER	"LogiCim"


bool	GetKicadSchemBoardFile(const char* szSchematic, CChars* pszFile);
bool	GetBoardFileKicadSchem(const char* szFile, CChars* pszSchematic);
void	GetKicadSchemBoardName(const char* szSchematic, CChars* pszName);
uint64	HashKicadSchematic(const char* szSchematic);
void	AppendKicadSchemList(CChars* pszText, const char* szWhat, CArrayChars* paszItems, size uiMost);
void	GetKicadSchemChangesText(CCircuitViews* pcCircuits, CChars* pszText, size uiMostOfEach);
void	FindBoardsToConvert(const char* szFolder, CArrayChars* paszSchematics, CArrayChars* paszFiles, CArrayChars* paszEdited, CArrayChars* paszGone);
bool	IsTextInFile(const char* szFile, const char* szText);
size	SaveConvertedBoards(CCircuitViews* pcConverted, CArrayProjectFilePtr* papsConverted, CArrayChars* paszNotWritten);


#endif // __KICAD_SCHEM_BOARD_FILES_H__

