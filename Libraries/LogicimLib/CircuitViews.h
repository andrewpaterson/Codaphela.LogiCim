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
#ifndef __CIRCUIT_VIEWS_H__
#define __CIRCUIT_VIEWS_H__
#include "MicroprocessorLib/CircuitSimulation.h"
#include "CircuitView.h"
#include "ProjectFile.h"


class CSubcircuitInstanceView;


typedef CArrayTemplatePtr<CCircuitView>	CArrayCircuitViewPtr;


//The circuits of a project, as the subcircuit editors of Logicim's CircuitEditor: each can be simulated on its own, on
//its top path, and placed in the others as instances.  It owns the circuits and the view paths through them; a
//circuit's top path is made with it.
//
//The circuits are in files (SProjectFile): the project's own, always the first, and those it includes, each a project
//of its own whose main circuit is a subcircuit here.  An included file's includes are included with it, a file reached
//by two routes once.  A circuit's type name is its own in its file, and Get finds one in the project by its key (see
//CCircuitView::GetKey), which for the project's own circuits is the type name.  A circuit can be placed in the others
//of its file, and a file's main circuit in any other file's that it doesn't include itself (CanPlace).  A file that
//includes itself, through others or not, is refused.  Circuits are kept in the order of their files.
//
//SaveXML writes a <Circuits> element as a file of the project has it: its main circuit (if it isn't the first), an
//<Include file="..."> for each file it includes and each of its own circuits' <Circuit type="...">, in the order they
//were added.  A file nothing in it is an instance of any more is left out.  Paths are relative to the file's folder.  The hash of the included files' circuits is saved with them, so
//a simulation saved with the file is known to be of these circuits (AreFilesAsSaved).  Without a filename, for undo, the
//included files' circuits are written too, each file's in a <File>, and paths are in full.
//
//LoadXML adds the circuits such an element holds, reads the files it includes that it hasn't the circuits of, and then
//gives each instance its subcircuit: the main circuit of its file, or the circuit of its type in the file it's in
//(SetInstanceCircuitViews).  A file that can't be read is missing (see SProjectFile): what's wrong is said in the
//messages (GetMessages), which are for the user, and the project loads all the same.
//
//The project's power-up state (what chips remember as their power comes, EPowerUpState) and its seed are kept here and
//given to each simulation made of its circuits (ApplyPowerUp).  It is Zero unless set, as every project saved before
//it was; <Circuits> has powerUp and powerUpSeed attributes when it isn't.  An included file's own are kept, to be saved
//with it, but aren't used here.
//
//A file converted from a schematic says so (SProjectFile::sSource), saved in it as a <Schematic>.  SetConverted keeps a
//hash of its circuits as they were converted, and IsEdited says whether they've been changed since.  SaveReplacedXML
//writes the project as SaveXML does for undo (each keeping what KeepReplaced says of the one it replaces), but with the files converted again in another CCircuitViews in place of its
//own, to be loaded as an undo is.
//
//A circuit is renamed with Rename, which gives every instance of it the new name too; CanRename says why a name won't
//do (empty, or another circuit's of its file).
class CCircuitViews
{
protected:
	CArrayProjectFilePtr	mapsFiles;  //The project's own first.
	CArrayCircuitViewPtr	mapcCircuits;
	CViewPaths				mcViewPaths;
	CArrayChars				maszMessages;
	bool					mbFilesAsSaved;

public:
	void			Init(void);
	void			Kill(void);

	CCircuitView*	Add(const char* szTypeName);
	CCircuitView*	Add(const char* szTypeName, SProjectFile* psFile);
	CCircuitView*	Get(const char* szKey);
	CCircuitView*	Get(SProjectFile* psFile, const char* szTypeName);
	bool			CanRename(const char* szKey, const char* szNewTypeName, CChars* pszReason);
	CCircuitView*	Rename(const char* szKey, const char* szNewTypeName);
	size			NumCircuits(void) const;
	CCircuitView*	Get(size uiIndex);

	size			NumFiles(void) const;
	SProjectFile*	GetFile(size uiIndex);
	SProjectFile*	FindFile(const char* szFullPath);
	SProjectFile*	GetOwnFile(void);
	CCircuitView*	GetFirst(SProjectFile* psFile);
	CCircuitView*	GetMain(SProjectFile* psFile);
	void			SetMain(CCircuitView* pcCircuit);
	SProjectFile*	AddNewFile(const char* szFilename);
	void			RemoveFile(SProjectFile* psFile);
	SProjectFile*	Include(const char* szFilename, SProjectFile* psInto, const char* szProjectFilename);
	bool			FileIncludes(SProjectFile* psFile, const char* szFullPath);
	void			GetIncludes(SProjectFile* psFile, CArrayChars* paszPaths, bool bUsedOnly = false);
	bool			CanRemoveInclude(SProjectFile* psFile);
	void			RemoveInclude(SProjectFile* psFile, CArrayProjectFilePtr* papsUnused);
	bool			CanPlace(CCircuitView* pcSubcircuit, CCircuitView* pcCircuit);
	bool			CanMoveToFile(const char* szKey, const char* szFilename, const char* szProjectFilename, CChars* pszReason);
	SProjectFile*	MoveToFile(CCircuitView* pcCircuit, const char* szFilename);
	const char*		FollowKey(CArrayChars* paszKeysBefore, const char* szKey);
	void			GetKeys(CArrayChars* paszKeys);
	void			SetInstanceFile(CComponentView* pcInstance, CCircuitView* pcCircuit);
	CArrayChars*	GetMessages(void);
	bool			AreFilesAsSaved(void) const;
	uint64			HashFileCircuits(SProjectFile* psFile);
	void			SaveFileXML(SProjectFile* psFile, CXMLWriter* pcWriter, bool bSource = true);
	void			SetConverted(SProjectFile* psFile);
	bool			IsEdited(SProjectFile* psFile);
	void			KeepReplaced(SProjectFile* psFile, SProjectFile* psReplaced, CCircuitView* pcReplaced);
	void			SaveReplacedXML(CXMLWriter* pcWriter, CCircuitViews* pcConverted, CArrayProjectFilePtr* papsConverted, const char* szProjectFilename);

	CViewPaths*		GetViewPaths(void);
	CViewPath*		GetTopPath(CCircuitView* pcCircuit);

	bool			SetInstanceCircuitViews(void);
	void			CheckPlugs(void);
	void			GetInstancesOutOfDate(CCircuitView* pcCircuit, CArrayComponentViewPtr* papcInstances);
	void			UpdateInstances(void);

	void			SaveXML(CXMLWriter* pcWriter, const char* szFilename);
	bool			LoadXML(CMarkupTag* pcCircuitsTag, const char* szFilename);

	void			SetPowerUp(EPowerUpState ePowerUpState, uint32 uiSeed);
	EPowerUpState	GetPowerUpState(void);
	uint32			GetPowerUpSeed(void);
	void			ApplyPowerUp(CCircuitSimulation* pcSimulation);

protected:
	SProjectFile*	AddFile(const char* szFullPath);
	void			RemoveFilesFrom(size uiFile);
	void			SaveCircuitsXML(SProjectFile* psFile, CXMLWriter* pcWriter, const char* szFilename, bool bSource = true);
	void			SaveTests(SProjectFile* psFile, CXMLWriter* pcWriter, const char* szFilename);
	void			SaveFileCircuits(SProjectFile* psFile, CXMLWriter* pcWriter, const char* szFilename);
	void			SaveIncludedXML(SProjectFile* psFile, CXMLWriter* pcWriter, uint64 uiContents, uint64 uiCircuits);
	uint64			HashConvertedCircuits(SProjectFile* psFile);
	void			ChangeFilePaths(SProjectFile* psFile, const char* szFilename, bool bRelative);
	bool			LoadFileXML(SProjectFile* psFile, CMarkupTag* pcCircuitsTag, const char* szFilename);
	bool			LoadSavedFilesXML(CMarkupTag* pcCircuitsTag);
	void			ReadFile(SProjectFile* psFile);
	bool			ReadFileCircuits(SProjectFile* psFile);
	bool			ReadIncludedFiles(size uiFirstFile, const char* szProjectPath);
	void			MakeMissingCircuit(SProjectFile* psFile);
	CCircuitView*	FindInstanceCircuitView(CSubcircuitInstanceView* pcInstance, SProjectFile* psFile);
	void			KillCircuits(SProjectFile* psFile);
	void			GetMovedCircuits(CCircuitView* pcCircuit, CArrayCircuitViewPtr* papcMoved, CArrayCircuitViewPtr* papcCopied);
	void			ChangeFile(CCircuitView* pcCircuit, SProjectFile* psFile);
	CCircuitView*	CopyToFile(CCircuitView* pcCircuit, SProjectFile* psFile);
	void			GetUsedFiles(CArrayProjectFilePtr* papsFiles);
	uint64			HashIncludedCircuits(void);
	bool			FileIncludes(SProjectFile* psFile, const char* szFullPath, CArrayChars* paszVisited);
};


bool	CircuitUses(CCircuitView* pcCircuit, CCircuitView* pcSubcircuit);
bool	CircuitUsesDirectly(CCircuitView* pcCircuit, CCircuitView* pcSubcircuit);


#endif // __CIRCUIT_VIEWS_H__

