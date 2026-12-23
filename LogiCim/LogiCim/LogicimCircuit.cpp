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
#include <stdlib.h>
#include "BaseLib/XMLWriter.h"
#include "BaseLib/Markup.h"
#include "StandardLib/Objects.h"
#include "StandardLib/ObjectReader.h"
#include "StandardLib/ObjectWriter.h"
#include "LogicimLib/CircuitFile.h"
#include "LogicimLib/CircuitTestRun.h"
#include "BaseLib/ConstructorCall.h"
#include "KicadLib/KicadPathVariables.h"
#include "KicadLib/KicadSymbolLibraries.h"
#include "KicadImporterLib/KicadSchemBoards.h"
#include "KicadImporterLib/KicadSchemBoardFiles.h"
#include "KicadImporterLib/KicadSchemFaultFinder.h"
#include "LogicimCircuit.h"


struct SLogicimKicadImport
{
	CKicadPathVariables			cVariables;
	CKicadSymbolLibraries		cLibraries;  //KiCad's, for the fields a schematic's copy of a symbol hasn't.
	CCircuitViews				cCircuits;
	CKicadSchemBoardImporter	cImporter;
	CChars						szFilename;  //The schematic's, or the file being converted again.
	CArrayChars					aszEdited;  //The files of the folder being converted again that won't be, and those whose schematic has gone.
	CArrayChars					aszGone;
};


#define LOGICIM_MAIN_CIRCUIT		"Main"
#define LOGICIM_MARKS_GONE			"Marks and tests of parts or pins that aren't there any more"
#define LOGICIM_POWER_UP_BATCHES	20  //A tick's batches of events while powering up, between looking whether it still is.
#define LOGICIM_POWER_UP_EVENTS		1000


//////////////////////////////////////////////////////////////////////////
//
// Setup makes the editor; see it.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimCircuit::Init(void)
{
	PreInit();

	mcColours.InitDark();
	mcFamilies.Init();
	masProjects.Init();
	mpcJobs = NULL;
	mpsImport = NULL;
	mszImportFaults.Init();

	PostInit();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimCircuit::Class(void)
{
	Transient();  //The editor's: its circuits are saved as XML, not as objects.
	U_Unknown(CFamilyVoltageConfigurationStore, mcFamilies);
	M_Pointer(mpEditor);
	U_Unknown(CCircuitColours, mcColours);
	U_Unknown(CArrayLogicimProjectStart, masProjects);
	U_Pointer(mpcJobs);
	U_String(mszImportFaults);
	U_Pointer(mpsImport);
}


//////////////////////////////////////////////////////////////////////////
//
// The editor is freed with this.  It only points to the families, it
// doesn't use them as it's freed.  An import still going is cancelled
// and thrown away.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimCircuit::Free(void)
{
	if (mpsImport != NULL)
	{
		mpsImport->cImporter.Cancel();
		mpsImport->cImporter.End();
		KillImport();
	}
	KillProjects();
	mszImportFaults.Kill();
	mcFamilies.Kill();
	mcColours.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The families, the fonts and the editor with an empty "Main" circuit
// being simulated.  Free still frees whatever was made when this fails.
// The circuit's text is coloured in eColourOrder, the canvas's.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::Setup(const char* szPropagationTimes, const char* szFontDirectory, EColourOrder eColourOrder)
{
	Ptr<CCircuitFonts>	pFonts;

	pFonts = LoadCircuitFonts(szFontDirectory, eColourOrder);
	OTMallocHeld<CCircuitEditor>(mpEditor, &mcFamilies, pFonts);
	if (!pFonts->HasFamilies() || !mcFamilies.Load(szPropagationTimes))
	{
		return false;
	}

	mpEditor->AddCircuit(LOGICIM_MAIN_CIRCUIT);
	mpEditor->GetCircuits()->SetPowerUp(PUS_Random, 1);
	if (!CreateSimulation())
	{
		return false;
	}
	StartProject("");
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//
// Simulates the circuit being edited afresh.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::CreateSimulation(void)
{
	return mpEditor->Simulate(mpEditor->GetCircuit() != NULL ? mpEditor->GetCircuit()->GetKey() : LOGICIM_MAIN_CIRCUIT);
}


//////////////////////////////////////////////////////////////////////////
//
// Starts the simulation again from nothing.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::Reset(void)
{
	return CreateSimulation();
}


//////////////////////////////////////////////////////////////////////////
//
// iTimeForward is in Logicim's time units (1/1024 ns).  Nothing runs
// while an edit is in progress.  While the circuit is powering up (its
// supplies ramping, its supervisors holding reset) it runs flat out
// instead, a batch of events a tick, so power up takes seconds rather
// than the hours its real milliseconds would at the running speed.
// Returns true if any events happened, so what the circuit shows may
// have changed.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::Run(int64 iTimeForward)
{
	CCircuitSimulation*	pcSimulation;

	pcSimulation = mpEditor->GetSimulation();
	if ((pcSimulation == NULL) || !mpEditor->CanRun())
	{
		return false;
	}
	if (pcSimulation->IsPoweringUp())
	{
		return RunPowerUp(pcSimulation);
	}
	return pcSimulation->RunToTime(iTimeForward);
}


//////////////////////////////////////////////////////////////////////////
//
// Up to LOGICIM_POWER_UP_BATCHES batches of LOGICIM_POWER_UP_EVENTS
// simultaneous events, until nothing is powering up.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::RunPowerUp(CCircuitSimulation* pcSimulation)
{
	int		iBatch;
	int		iEvent;
	bool	bAnyRun;

	bAnyRun = false;
	for (iBatch = 0; iBatch < LOGICIM_POWER_UP_BATCHES; iBatch++)
	{
		for (iEvent = 0; iEvent < LOGICIM_POWER_UP_EVENTS; iEvent++)
		{
			if (!pcSimulation->RunSimultaneous())
			{
				return bAnyRun;
			}
			bAnyRun = true;
		}
		if (!pcSimulation->IsPoweringUp())
		{
			break;
		}
	}
	return bAnyRun;
}


//////////////////////////////////////////////////////////////////////////
//
// szFilename is the project's file from now on, if it was saved, and it
// has no changes, unless one of the files it includes was left as
// something else wrote it (see CCircuitEditor::Save): what was changed in
// it here is still to be saved.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::Save(const char* szFilename, bool bOverwrite)
{
	CArrayProjectFilePtr	apsChanged;
	CArrayProjectFilePtr	apsOnDisk;
	SLogicimProjectStart*	psProject;
	bool					bResult;

	bResult = mpEditor->Save(szFilename, bOverwrite);
	psProject = GetProject();
	if (bResult && (psProject != NULL))
	{
		psProject->szFilename.Set(szFilename);
		apsChanged.Init();
		apsOnDisk.Init();
		mpEditor->GetChangedFiles(&apsChanged, &apsOnDisk);
		if (apsChanged.IsEmpty())
		{
			psProject->uiSavedId = GetChangeId();
		}
		apsOnDisk.Kill();
		apsChanged.Kill();
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// szFilename is the project's file from now on, if it was loaded.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::Load(const char* szFilename)
{
	bool	bResult;

	bResult = mpEditor->Load(szFilename);
	if (bResult)
	{
		StartProject(szFilename);
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// With pcJobs an import's circuits are laid out on their threads; with
// NULL, on the thread that begins the import.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimCircuit::SetJobs(CJobs* pcJobs)
{
	mpcJobs = pcJobs;
}


//////////////////////////////////////////////////////////////////////////
//
// Converts the KiCad schematic to a circuit named as its file ("Audio
// Board"), with a circuit for each board drawn on it (a symbol with a
// Schematic property, found through KiCad's path variables), and the
// boards drawn on those, and the placeholder subcircuits made for its
// parts, and loads them as a project is loaded so the import can be
// undone.  pcProgress (NULL for none) is told each board's steps.  Each
// board is in a file of its own by where its schematic is, and one whose
// file is there already is used as it is (see GetKicadSchemBoardFile).  The
// project's file is the schematic's own, not yet written, or none if the
// schematic isn't under a Kicad folder.  If it can't be imported the
// project is left as it was.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::ImportKicadSchematic(const char* szFilename, CKicadSchemImportProgress* pcProgress)
{
	BeginImportKicadSchematic(szFilename, pcProgress);
	return EndImportKicadSchematic();
}


//////////////////////////////////////////////////////////////////////////
//
// Builds the schematic's circuits and has them laid out (see
// CKicadSchemBoardImporter): with jobs their threads lay them out from
// here on, and tell pcProgress their steps, until
// IsImportKicadSchematicDone.  The project isn't touched until
// EndImportKicadSchematic, which there must be whatever this returns.
// False if the circuits couldn't be built, or an import is going already.
// Those built of a schematic that couldn't be are laid out no further:
// nothing will come of them.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::BeginImportKicadSchematic(const char* szFilename, CKicadSchemImportProgress* pcProgress)
{
	if (!MakeImport(pcProgress))
	{
		return false;
	}
	mpsImport->szFilename.Append(szFilename);
	return CancelUnbegun(mpsImport->cImporter.Begin(szFilename));
}


//////////////////////////////////////////////////////////////////////////
//
// An importer of boards to files of their own, for a Begin to give what it
// imports.  False if there's one already.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::MakeImport(CKicadSchemImportProgress* pcProgress)
{
	if (mpsImport != NULL)
	{
		return gcLogger.Error2(__METHOD__, " A KiCad schematic is being imported already.", NULL);
	}

	mpsImport = NewMalloc<SLogicimKicadImport>();
	mpsImport->szFilename.Init();
	mpsImport->aszEdited.Init();
	mpsImport->aszGone.Init();
	mpsImport->cVariables.Init();
	mpsImport->cVariables.LoadKicadCommon();
	mpsImport->cLibraries.Init(&mpsImport->cVariables);
	mpsImport->cLibraries.LoadGlobalTable();
	mpsImport->cCircuits.Init();
	mpsImport->cCircuits.SetPowerUp(PUS_Random, 1);
	mpsImport->cImporter.Init(&mpsImport->cCircuits, mpEditor->GetFonts(), &mpsImport->cVariables);
	mpsImport->cImporter.SetProgress(pcProgress);
	mpsImport->cImporter.SetJobs(mpcJobs);
	mpsImport->cImporter.SetFamilies(&mcFamilies);
	mpsImport->cImporter.SetLibraries(&mpsImport->cLibraries);
	mpsImport->cImporter.SetFiles();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The import, if it couldn't be begun, is laid out no further: nothing will
// come of it.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::CancelUnbegun(bool bBegun)
{
	if (!bBegun)
	{
		mpsImport->cImporter.Cancel();
	}
	return bBegun;
}


//////////////////////////////////////////////////////////////////////////
//
// Every circuit of the import begun has been laid out: ending it won't
// wait.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::IsImportKicadSchematicDone(void)
{
	return (mpsImport == NULL) || mpsImport->cImporter.IsDone();
}


//////////////////////////////////////////////////////////////////////////
//
// The import begun is given up: its circuits stop being laid out, each
// at its next step (see CKicadSchemBoardImporter::Cancel), and
// EndImportKicadSchematic doesn't wait long and leaves the project as it
// was.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimCircuit::CancelImportKicadSchematic(void)
{
	if (mpsImport != NULL)
	{
		mpsImport->cImporter.Cancel();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Waits for the import's circuits to be laid out and loads them in place
// of the project's.  False, with the project as it was, if they couldn't
// be made or loaded, the import was cancelled, or none was begun.  What
// it couldn't make whole of the boards it built is kept, loaded or not
// (GetImportFaults).
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::EndImportKicadSchematic(void)
{
	CCircuitView*	pcTop;
	bool			bResult;
	CChars			szSchematic;
	CChars			szProject;

	mszImportFaults.Clear();
	if (mpsImport == NULL)
	{
		return false;
	}

	pcTop = mpsImport->cImporter.End();
	bResult = (pcTop != NULL) && LoadCircuits(&mpsImport->cCircuits, pcTop, mpsImport->szFilename.Text());
	if (bResult)
	{
		//As imported it has no changes: it can be imported again.
		GetFullPath(&szSchematic, mpsImport->szFilename.Text());
		szProject.Init();
		GetKicadSchemBoardFile(szSchematic.Text(), &szProject);
		StartProject(szProject.Text());
		szProject.Kill();
		szSchematic.Kill();
	}
	mpsImport->cImporter.GetFaultsText(&mszImportFaults, LOGICIM_IMPORT_FAULTS_SHOWN);
	KillImport();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// The boards drawn on the schematic of the last import ended that it
// couldn't make whole: for each kind of fault a line saying what and how
// many, then the first few a line each and a line counting the rest (see
// CKicadSchemBoardImporter::GetFaultsText).  Empty if every board is
// whole.  An import cancelled has them too, as they come of building its
// circuits, which is done before it can be cancelled.
//
//////////////////////////////////////////////////////////////////////////
const char* CLogicimCircuit::GetImportFaults(void)
{
	return mszImportFaults.Text();
}


//////////////////////////////////////////////////////////////////////////
//
// The file of the circuit edited was converted from a KiCad schematic, so it
// can be again.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::CanConvertAgain(void)
{
	CCircuitView*	pcCircuit;

	pcCircuit = (mpEditor.IsNotNull() && (mpEditor->GetCircuits() != NULL)) ? mpEditor->GetCircuit() : NULL;
	return (pcCircuit != NULL) && !pcCircuit->GetFile()->sSource.IsEmpty();
}


//////////////////////////////////////////////////////////////////////////
//
// Begins converting the file of the circuit edited again from its KiCad
// schematic, as BeginImportKicadSchematic does; EndConvertAgain must follow.
// False if it wasn't converted from one, or that can't be read.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::BeginConvertAgain(CKicadSchemImportProgress* pcProgress)
{
	SProjectFile*	psFile;
	CChars			szFile;
	CArrayChars		aszSchematics;
	CArrayChars		aszFiles;
	bool			bResult;

	if (!CanConvertAgain() || !MakeImport(pcProgress))
	{
		return false;
	}
	psFile = mpEditor->GetCircuit()->GetFile();
	GetFullPath(&szFile, psFile->IsOwn() ? GetFilename() : psFile->szPath.Text());
	mpsImport->szFilename.Append(szFile);
	aszSchematics.Init();
	aszFiles.Init();
	aszSchematics.Add(psFile->sSource.szSchematic.Text());
	aszFiles.Add(szFile.Text());
	bResult = mpsImport->cImporter.Begin(&aszSchematics, &aszFiles);
	aszFiles.Kill();
	aszSchematics.Kill();
	szFile.Kill();
	return CancelUnbegun(bResult);
}


//////////////////////////////////////////////////////////////////////////
//
// The marks on faults, and the tests, that the files converted no longer have
// the part or pin for (see GetMarksGone and GetTestsGone).
//
//////////////////////////////////////////////////////////////////////////
static void GetConvertedMarksGone(CCircuitViews* pcConverted, CArrayProjectFilePtr* papsConverted, CArrayChars* paszGone)
{
	size	i;

	for (i = 0; i < papsConverted->NumElements(); i++)
	{
		GetMarksGone(pcConverted, papsConverted->GetPtr(i), paszGone);
		GetTestsGone(pcConverted, papsConverted->GetPtr(i), paszGone);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Waits for the file to be converted and puts it in place of the project's,
// with any board it now draws that the project hasn't: a change undo takes
// back.  The other files stay as they are here.  False, with the project as
// it was, as EndImportKicadSchematic.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::EndConvertAgain(void)
{
	CArrayProjectFilePtr	apsConverted;
	CArrayChars				aszGone;
	SProjectFile*			psFile;
	bool					bResult;
	size					i;

	mszImportFaults.Clear();
	if (mpsImport == NULL)
	{
		return false;
	}
	bResult = false;
	aszGone.Init();
	if (mpsImport->cImporter.End() != NULL)
	{
		apsConverted.Init();
		mpsImport->cImporter.GetConvertedFiles(&apsConverted);
		for (i = apsConverted.NumElements(); i > 0; i--)
		{
			psFile = apsConverted.GetPtr(i - 1);
			if (!IsSamePath(psFile->szPath.Text(), mpsImport->szFilename.Text()) && (mpEditor->GetCircuits()->FindFile(psFile->szPath.Text()) != NULL))
			{
				apsConverted.RemoveAt(i - 1);
			}
		}
		bResult = mpEditor->ReplaceFiles(&mpsImport->cCircuits, &apsConverted, GetFilename());
		GetConvertedMarksGone(&mpsImport->cCircuits, &apsConverted, &aszGone);
		apsConverted.Kill();
	}
	mpsImport->cImporter.GetFaultsText(&mszImportFaults, LOGICIM_IMPORT_FAULTS_SHOWN);
	AppendKicadSchemList(&mszImportFaults, LOGICIM_MARKS_GONE, &aszGone, LOGICIM_IMPORT_FAULTS_SHOWN);
	aszGone.Kill();
	KillImport();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Begins converting again every LogiCim file under the folder that was
// converted from KiCad (see FindBoardsToConvert); EndConvertFolder must
// follow.  False if there's none, or none can be.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::BeginConvertFolder(const char* szFolder, CKicadSchemImportProgress* pcProgress)
{
	CArrayChars	aszSchematics;
	CArrayChars	aszFiles;
	bool		bResult;

	if (!MakeImport(pcProgress))
	{
		return false;
	}
	aszSchematics.Init();
	aszFiles.Init();
	FindBoardsToConvert(szFolder, &aszSchematics, &aszFiles, &mpsImport->aszEdited, &mpsImport->aszGone);
	bResult = mpsImport->cImporter.Begin(&aszSchematics, &aszFiles);
	aszFiles.Kill();
	aszSchematics.Kill();
	return CancelUnbegun(bResult);
}


//////////////////////////////////////////////////////////////////////////
//
// Waits for the folder's boards to be converted and writes their files.
// What was done is appended to pszText (initialised): how many, then each of
// those that weren't, by why.  *pbProject is whether one of the files written
// is the project's or one it includes.  False if none was written, as when
// it was cancelled.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::EndConvertFolder(CChars* pszText, bool* pbProject)
{
	CArrayProjectFilePtr	apsConverted;
	CArrayChars				aszNotWritten;
	CArrayChars				aszGone;
	CChars					szProject;
	size					uiWritten;
	size					i;

	*pbProject = false;
	mszImportFaults.Clear();
	if (mpsImport == NULL)
	{
		return false;
	}
	uiWritten = 0;
	aszNotWritten.Init();
	aszGone.Init();
	if (mpsImport->cImporter.End() != NULL)
	{
		apsConverted.Init();
		mpsImport->cImporter.GetConvertedFiles(&apsConverted);
		uiWritten = SaveConvertedBoards(&mpsImport->cCircuits, &apsConverted, &aszNotWritten);
		GetConvertedMarksGone(&mpsImport->cCircuits, &apsConverted, &aszGone);
		GetFullPath(&szProject, GetFilename());
		for (i = 0; i < apsConverted.NumElements(); i++)
		{
			*pbProject |= IsSamePath(apsConverted.GetPtr(i)->szPath.Text(), szProject.Text()) || (mpEditor->GetCircuits()->FindFile(apsConverted.GetPtr(i)->szPath.Text()) != NULL);
		}
		szProject.Kill();
		apsConverted.Kill();
	}
	pszText->Append("Boards converted again: ");
	pszText->Append(uiWritten);
	pszText->AppendNewLine();
	AppendKicadSchemList(pszText, "Boards changed in LogiCim, left as they are", &mpsImport->aszEdited, MAX_SIZE);
	AppendKicadSchemList(pszText, "Boards whose KiCad schematic isn't there any more, left as they are", &mpsImport->aszGone, MAX_SIZE);
	AppendKicadSchemList(pszText, "Boards whose file couldn't be written", &aszNotWritten, MAX_SIZE);
	AppendKicadSchemList(pszText, LOGICIM_MARKS_GONE, &aszGone, MAX_SIZE);
	aszGone.Kill();
	aszNotWritten.Kill();
	mpsImport->cImporter.GetFaultsText(&mszImportFaults, LOGICIM_IMPORT_FAULTS_SHOWN);
	KillImport();
	return uiWritten > 0;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimCircuit::KillImport(void)
{
	mpsImport->cImporter.Kill();
	mpsImport->cCircuits.Kill();
	mpsImport->cLibraries.Kill();
	mpsImport->cVariables.Kill();
	mpsImport->aszGone.Kill();
	mpsImport->aszEdited.Kill();
	mpsImport->szFilename.Kill();
	free(mpsImport);
	mpsImport = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Replaces the project with a new one, an empty "Main" circuit being
// simulated as LogiCim starts with, which hasn't a file yet.  It's loaded
// as a project is loaded, so it can be undone back to the old one.  If
// it can't be made the project is left as it was.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::NewProject(void)
{
	CCircuitViews	cCircuits;
	CCircuitView*	pcTop;
	bool			bResult;

	cCircuits.Init();
	cCircuits.SetPowerUp(PUS_Random, 1);
	pcTop = cCircuits.Add(LOGICIM_MAIN_CIRCUIT);
	bResult = (pcTop != NULL) && LoadCircuits(&cCircuits, pcTop, "New Project");
	if (bResult)
	{
		StartProject("");
	}
	cCircuits.Kill();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// The circuits, with pcTop simulated, in place of the project's, loaded
// as a project is loaded so it can be undone.  szSource names them in
// errors.  If they can't be loaded the project is left as it was.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::LoadCircuits(CCircuitViews* pcCircuits, CCircuitView* pcTop, const char* szSource)
{
	CXMLWriter	cWriter;
	CMarkup		cMarkup;
	CMarkupTag*	pcRoot;
	bool		bResult;

	cWriter.Init();
	SaveCircuitsXML(pcCircuits, pcTop, NULL, &cWriter);
	cMarkup.Init();
	pcRoot = ReadCircuitTextRoot(&cMarkup, cWriter.GetText(), szSource, "Circuits");
	bResult = (pcRoot != NULL) && mpEditor->LoadXML(pcRoot, szSource);
	cMarkup.Kill();
	cWriter.Kill();
	if (bResult)
	{
		mpEditor->PushUndo(false);
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CCircuitEditor* CLogicimCircuit::GetEditor(void) { return &mpEditor; }
CCircuitColours* CLogicimCircuit::GetColours(void) { return &mcColours; }
CCircuitFonts* CLogicimCircuit::GetFonts(void) { return mpEditor->GetFonts(); }
CFamilyVoltageConfigurationStore* CLogicimCircuit::GetFamilies(void) { return &mcFamilies; }


//////////////////////////////////////////////////////////////////////////
//
// The project the current undo snapshot is of: the start nearest before
// it in the undo stack.  One whose start was dropped off the bottom of
// the stack is the latest that started before the oldest snapshot kept.
// NULL before Setup.
//
//////////////////////////////////////////////////////////////////////////
SLogicimProjectStart* CLogicimCircuit::GetProject(void)
{
	CUndoStack*				pcUndo;
	SLogicimProjectStart*	psProject;
	SLogicimProjectStart*	psBefore;
	size					uiIndex;
	size					uiId;
	size					i;

	if (mpEditor.IsNull())
	{
		return NULL;
	}
	pcUndo = mpEditor->GetUndoStack();
	if (pcUndo->NumSnapshots() == 0)
	{
		return NULL;
	}
	for (uiIndex = pcUndo->GetCurrent() + 1; uiIndex > 0; uiIndex--)
	{
		uiId = pcUndo->GetId(uiIndex - 1);
		for (i = 0; i < masProjects.NumElements(); i++)
		{
			psProject = masProjects.Get(i);
			if (psProject->uiId == uiId)
			{
				return psProject;
			}
		}
	}

	uiId = pcUndo->GetId(0);
	psBefore = NULL;
	for (i = 0; i < masProjects.NumElements(); i++)
	{
		psProject = masProjects.Get(i);
		if ((psProject->uiId < uiId) && ((psBefore == NULL) || (psProject->uiId > psBefore->uiId)))
		{
			psBefore = psProject;
		}
	}
	return psBefore;
}


//////////////////////////////////////////////////////////////////////////
//
// The undo snapshot of the project's last change: the current one, or the
// one before the changes only to the selection that came after it.
// MAX_SIZE if there are none.
//
//////////////////////////////////////////////////////////////////////////
size CLogicimCircuit::GetChangeId(void)
{
	CUndoStack*	pcUndo;
	size		uiIndex;

	pcUndo = mpEditor->GetUndoStack();
	if (pcUndo->NumSnapshots() == 0)
	{
		return MAX_SIZE;
	}
	uiIndex = pcUndo->GetCurrent();
	while ((uiIndex > 0) && pcUndo->IsSelectionOnly(uiIndex))
	{
		uiIndex--;
	}
	return pcUndo->GetId(uiIndex);
}


//////////////////////////////////////////////////////////////////////////
//
// A project starts at the current undo snapshot, with szFilename (empty
// for none) and no changes.  Starts no longer in the undo stack (undone,
// then pushed over) are forgotten, as are those that fell off its bottom
// but the latest of them, whose snapshots may still be there.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimCircuit::StartProject(const char* szFilename)
{
	CUndoStack*				pcUndo;
	SLogicimProjectStart*	psProject;
	size					uiOldest;
	size					uiLatestBefore;
	size					i;

	pcUndo = mpEditor->GetUndoStack();
	uiOldest = pcUndo->GetId(0);
	uiLatestBefore = MAX_SIZE;
	for (i = 0; i < masProjects.NumElements(); i++)
	{
		psProject = masProjects.Get(i);
		if ((psProject->uiId < uiOldest) && ((uiLatestBefore == MAX_SIZE) || (psProject->uiId > uiLatestBefore)))
		{
			uiLatestBefore = psProject->uiId;
		}
	}
	for (i = masProjects.NumElements(); i > 0; i--)
	{
		psProject = masProjects.Get(i - 1);
		if ((psProject->uiId < uiOldest) ? (psProject->uiId != uiLatestBefore) : (pcUndo->FindId(psProject->uiId) == ARRAY_ELEMENT_NOT_FOUND))
		{
			psProject->szFilename.Kill();
			masProjects.RemoveAt(i - 1);
		}
	}

	psProject = masProjects.Add();
	psProject->uiId = pcUndo->GetCurrentId();
	psProject->uiSavedId = GetChangeId();
	psProject->szFilename.Init(szFilename);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimCircuit::KillProjects(void)
{
	size	i;

	for (i = 0; i < masProjects.NumElements(); i++)
	{
		masProjects.Get(i)->szFilename.Kill();
	}
	masProjects.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The file of the project being edited, empty if it hasn't one.  It
// follows undo and redo back and forth over a project's start.
//
//////////////////////////////////////////////////////////////////////////
const char* CLogicimCircuit::GetFilename(void)
{
	SLogicimProjectStart*	psProject;

	psProject = GetProject();
	return (psProject != NULL) ? psProject->szFilename.Text() : (char*)"";
}


//////////////////////////////////////////////////////////////////////////
//
// The project has changed since it was saved, loaded, imported or made:
// its last change isn't the one it was saved in.  Undoing back to that
// one leaves it unchanged again.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimCircuit::IsModified(void)
{
	SLogicimProjectStart*	psProject;

	psProject = GetProject();
	return (psProject != NULL) && (GetChangeId() != psProject->uiSavedId);
}
int64 CLogicimCircuit::GetTime(void) { return (mpEditor->GetSimulation() != NULL) ? mpEditor->GetSimulation()->GetTime() : -1; }
