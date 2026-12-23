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
#ifndef __PROJECT_FILE_H__
#define __PROJECT_FILE_H__
#include "BaseLib/ArrayChars.h"
#include "BaseLib/ArrayTemplatePtr.h"
#include "MicroprocessorLib/CircuitSimulation.h"
#include "CircuitSource.h"
#include "FaultMarks.h"
#include "CircuitTest.h"


class CCircuitView;


//Between a file's path and a circuit's type name in the circuit's key (see CCircuitView::GetKey).
#define CIRCUIT_KEY_SEPARATOR	'|'


//One of the files a project's circuits are in (see CCircuitViews): the project's own, which has no path here, or one it
//includes, known by its full path.  Each is a project itself, which opens on its own.  Its main circuit is the one that
//stands for it in the files that include it; its others are its own, and no other file can place them.
//
//A file that couldn't be read is missing: its main circuit is then only the pins that the instances of it were saved
//with.  Such a file is never written.
//
//uiContents and uiCircuits are hashes of the file's bytes and of its circuits as they were when it was read or last
//written, 0 for the project's own and for a missing one.  sSource is what the file was converted from, if it was, and
//cMarks are on the faults that checks find in that.  cTests are what its circuits are meant to do.
struct SProjectFile
{
	CChars			szPath;
	CCircuitView*	pcMain;		//NULL for the first of its circuits.
	CArrayChars		aszIncludes;	//Full paths of the files it includes itself.
	EPowerUpState	ePowerUpState;
	uint32			uiPowerUpSeed;
	bool			bMissing;
	uint64			uiContents;
	uint64			uiCircuits;
	SCircuitSource	sSource;
	CFaultMarks		cMarks;
	CCircuitTests	cTests;

	void	Init(const char* szFullPath);
	void	Kill(void);
	bool	IsOwn(void);
	void	AppendName(CChars* pszDest);
};


typedef CArrayTemplatePtr<SProjectFile>	CArrayProjectFilePtr;


void	GetFullPath(CChars* pszDest, const char* szFilename);
bool	IsSamePath(const char* szPath1, const char* szPath2);
void	GetFileDirectory(CChars* pszDest, const char* szFilename);
void	ChangeFilePath(CChars* pszPath, const char* szDirectory, bool bRelative);
uint64	HashFileContents(const char* szFilename);


#endif // __PROJECT_FILE_H__

