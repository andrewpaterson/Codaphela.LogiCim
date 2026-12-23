/** ---------------- COPYRIGHT NOTICE, DISCLAIMER, and LICENSE ------------- **

Copyright (c) 2026 Andrew Paterson

This file is part of The Codaphela Project: Codaphela LogiCim

Codaphela LogiCim is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Codaphela LogiCim is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Codaphela LogiCim.  If not, see <http://www.gnu.org/licenses/>.

** ------------------------------------------------------------------------ **/
#ifndef __LOGICIM_CIRCUIT_H__
#define __LOGICIM_CIRCUIT_H__
#include "MicroprocessorLib/CircuitSimulation.h"
#include "MicroprocessorLib/FamilyVoltageConfigurationStore.h"
#include "LogicimLib/CircuitEditor.h"
#include "LogicimLib/CircuitFonts.h"
#include "BaseLib/ArrayTemplate.h"
#include "BaseLib/Jobs.h"
#include "KicadImporterLib/KicadSchemImportProgress.h"


//Where a project starts in the editor's undo stack (made, loaded or imported), its file and the state it was saved
//in.  The snapshots after it, up to the next project's start, are its.
struct SLogicimProjectStart
{
	size	uiId;		//The undo snapshot the project started at.
	size	uiSavedId;	//The undo snapshot of its last change when it was saved (or started), MAX_SIZE if it never was.
	CChars	szFilename;	//Its file, empty if it hasn't one.
};


typedef CArrayTemplate<SLogicimProjectStart>	CArrayLogicimProjectStart;


//What a KiCad schematic is imported with, from when the import begins to when it ends (LogicimCircuit.cpp).
struct SLogicimKicadImport;


//LogiCim's editor and the circuits in it.  It starts with an empty "Main" circuit, simulated on its top view path.  A
//project loaded, or a KiCad schematic imported (see CKicadSchemLogicimConverter), replaces it.  It is an object held by the window's
//content; Setup makes the editor.  It knows the project's file: the one it was loaded from or saved to, or after an import the
//one its schematic is converted to (see GetKicadSchemBoardFile); empty until there's one.  Undo goes back past a project's start to the
//project before it, so each project's start is kept (masProjects) and the project, its file and whether it has changes
//are those of the start the current snapshot comes after.
//
//An import is begun and ended (BeginImportKicadSchematic, EndImportKicadSchematic; ImportKicadSchematic is both).
//Between the two the boards' circuits are laid out, which is nearly all of its time: by the jobs' threads if it has
//jobs (SetJobs), as many at once as they have, while the caller's thread is free to show how it's going until
//IsImportKicadSchematicDone.  The project is only replaced by End.  Meanwhile the import can be cancelled
//(CancelImportKicadSchematic): the circuits stop being laid out, and End, which there must still be, leaves the project
//as it was.
//
//Boards converted already can be again, begun and ended the same way: one of the project's files
//(BeginConvertAgain, EndConvertAgain), a change undo takes back, or the files under a folder (BeginConvertFolder,
//EndConvertFolder), which are written.
//The most boards of each kind of fault that an import names; the rest are counted (see
//CLogicimCircuit::GetImportFaults).
#define LOGICIM_IMPORT_FAULTS_SHOWN	3


class CLogicimCircuit : public CObject
{
CONSTRUCTABLE(CLogicimCircuit);
DESTRUCTABLE(CLogicimCircuit);
protected:
	CFamilyVoltageConfigurationStore	mcFamilies;
	Ptr<CCircuitEditor>					mpEditor;  //It holds the circuit fonts.
	CCircuitColours						mcColours;
	CArrayLogicimProjectStart			masProjects;  //The projects in the undo stack, the oldest first.
	CJobs*								mpcJobs;  //What lays an import's circuits out, NULL for the importing thread.
	SLogicimKicadImport*				mpsImport;  //While a KiCad schematic is being imported.
	CChars								mszImportFaults;  //What the last import couldn't make whole, see GetImportFaults.

public:
	void				Init(void);
	void				Class(void) override;
	void				Free(void) override;

	bool				Setup(const char* szPropagationTimes, const char* szFontDirectory, EColourOrder eColourOrder);

	bool				Reset(void);
	bool				Run(int64 iTimeForward);
	bool				RunPowerUp(CCircuitSimulation* pcSimulation);
	bool				Save(const char* szFilename, bool bOverwrite = false);
	bool				Load(const char* szFilename);
	void				SetJobs(CJobs* pcJobs);  //They outlive this.
	bool				ImportKicadSchematic(const char* szFilename, CKicadSchemImportProgress* pcProgress = NULL);
	bool				BeginImportKicadSchematic(const char* szFilename, CKicadSchemImportProgress* pcProgress = NULL);
	bool				IsImportKicadSchematicDone(void);
	void				CancelImportKicadSchematic(void);
	bool				EndImportKicadSchematic(void);
	const char*			GetImportFaults(void);
	bool				CanConvertAgain(void);
	bool				BeginConvertAgain(CKicadSchemImportProgress* pcProgress = NULL);
	bool				EndConvertAgain(void);
	bool				BeginConvertFolder(const char* szFolder, CKicadSchemImportProgress* pcProgress = NULL);
	bool				EndConvertFolder(CChars* pszText, bool* pbProject);
	bool				NewProject(void);

	CCircuitEditor*		GetEditor(void);
	CCircuitColours*	GetColours(void);
	CCircuitFonts*		GetFonts(void);
	CFamilyVoltageConfigurationStore*	GetFamilies(void);
	const char*			GetFilename(void);
	bool				IsModified(void);
	int64				GetTime(void);

protected:
	bool				CreateSimulation(void);
	bool				LoadCircuits(CCircuitViews* pcCircuits, CCircuitView* pcTop, const char* szSource);
	bool				MakeImport(CKicadSchemImportProgress* pcProgress);
	bool				CancelUnbegun(bool bBegun);
	void				KillImport(void);
	void				StartProject(const char* szFilename);
	SLogicimProjectStart*	GetProject(void);
	size				GetChangeId(void);
	void				KillProjects(void);
};


#endif // __LOGICIM_CIRCUIT_H__

