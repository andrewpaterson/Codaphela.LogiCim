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
#include <stdio.h>
#include <stdlib.h>
#include "BaseLib/Logger.h"
#include "BaseLib/FileUtil.h"
#include "StandardLib/Objects.h"
#include "SupportLib/ImageColourConverter.h"
#include "SupportLib/TrueTypeFontFactory.h"
#include "WindowLib/JewelTheme.h"
#include "WindowLib/FillContainer.h"
#include "LogicimComponentChooser.h"
#include "LogicimWindowContent.h"
#include "LogicimWindowContentInternal.h"


//////////////////////////////////////////////////////////////////////////
//
// A Place.Subcircuit.<type name> command for each of the circuits in the
// project's own file (an included one's are private to it, but for its
// main circuit, which is placed from the component chooser), with the keys the project keeps with it (see
// CCircuitView::SetPlaceKeys), as the circuits change: after a load, an
// undo, a new subcircuit.  A key another command already has there is
// dropped, from the project too, without saying.  Kept by the project,
// not the keymap, and given in the component chooser, not listed there.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::FollowSubcircuitCommands(void)
{
	CCircuitViews*		pcCircuits;
	Ptr<CCommand>		pCommand;
	size				i;
	bool				bChanged;

	if (mpLogicimCircuit.IsNull() || (mpLogicimCircuit->GetEditor()->GetCircuits() == NULL))
	{
		return;
	}
	pcCircuits = mpLogicimCircuit->GetEditor()->GetCircuits();
	bChanged = false;

	//The commands of circuits that have gone.
	for (i = mpCommands->NumCommands(); i > 0; i--)
	{
		pCommand = mpCommands->GetCommand(i - 1);
		if ((strncmp(pCommand->GetName(), LOGICIM_PLACE_SUBCIRCUIT, strlen(LOGICIM_PLACE_SUBCIRCUIT)) == 0) && (pcCircuits->Get(&pCommand->GetName()[strlen(LOGICIM_PLACE_SUBCIRCUIT)]) == NULL))
		{
			mpCommands->Remove(pCommand->GetName(), mpWindow->GetComponentInput());
			bChanged = true;
		}
	}

	for (i = 0; i < pcCircuits->NumCircuits(); i++)
	{
		if (pcCircuits->Get(i)->GetFile()->IsOwn())
		{
			bChanged |= FollowSubcircuitCommand(pcCircuits->Get(i));
		}
	}

	if (bChanged && (mpWindow->GetComponentInput() != NULL))
	{
		mpCommands->BindKeys(mpWindow->GetComponentInput());
	}
}


//////////////////////////////////////////////////////////////////////////
//
// pcCircuit's command, made if it has none, with the project's keys for
// it.  True if either changed.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::FollowSubcircuitCommand(CCircuitView* pcCircuit)
{
	Ptr<CCommand>		pCommand;
	CCommandKeyList		cKeys;
	CCommandKeyList		cKept;
	CChars				szName;
	CChars				szText;
	size				i;
	size				j;
	bool				bChanged;
	bool				bTaken;

	bChanged = false;
	pCommand = FindLogicimPlaceCommand(&mpCommands, pcCircuit->GetTypeName(), true);
	if (pCommand.IsNull())
	{
		szName.Init(LOGICIM_PLACE_SUBCIRCUIT);
		szName.Append(pcCircuit->GetTypeName());
		szText.Init("Add ");
		szText.Append(pcCircuit->GetTypeName());
		pCommand = mpCommands->Add(szName.Text(), szText.Text(), "", Ptr<CImageCel>(), this, &CLogicimWindowContent::PlaceSubcircuitCommand);
		pCommand->SetContext(LOGICIM_CIRCUIT_CONTEXT);
		pCommand->AllowContext(COMPONENT_INPUT_GLOBAL_CONTEXT);
		pCommand->SetKeptByKeymap(false);
		pCommand->SetListedInKeymap(false);
		szText.Kill();
		szName.Kill();
		bChanged = true;
	}

	cKeys.Init();
	ReadPlaceKeys(pcCircuit->GetPlaceKeys(), &cKeys);
	if (!pCommand->GetKeyList()->HasSameKeys(&cKeys))
	{
		cKept.Init();
		for (i = 0; i < cKeys.NumKeys(); i++)
		{
			bTaken = false;
			for (j = 0; !bTaken && (j < mpCommands->NumCommands()); j++)
			{
				bTaken = (mpCommands->GetCommand(j) != pCommand) && mpCommands->GetCommand(j)->GetKeyList()->Contains(cKeys.GetContext(i), cKeys.GetKeys(i));
			}
			if (!bTaken && pCommand->IsContextAllowed(cKeys.GetContext(i)))
			{
				cKept.Add(cKeys.GetContext(i), cKeys.GetKeys(i));
			}
		}
		pCommand->SetKeys(&cKept);
		if (cKept.NumKeys() != cKeys.NumKeys())
		{
			szText.Init();
			WritePlaceKeys(&cKept, &szText);
			pcCircuit->SetPlaceKeys(szText.Text());
			szText.Kill();
		}
		cKept.Kill();
		bChanged = true;
	}
	cKeys.Kill();
	return bChanged;
}


//////////////////////////////////////////////////////////////////////////
//
// The subcircuits' commands' keys, as the component chooser (or a key
// moved in Settings' Keymap) left them, go into the project as a change that can be undone.
// True if any had changed.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::KeepSubcircuitKeys(void)
{
	CCircuitViews*	pcCircuits;
	CCircuitView*	pcCircuit;
	Ptr<CCommand>	pCommand;
	CChars			szText;
	size			i;
	bool			bChanged;

	if (mpLogicimCircuit.IsNull() || (mpLogicimCircuit->GetEditor()->GetCircuits() == NULL))
	{
		return false;
	}
	pcCircuits = mpLogicimCircuit->GetEditor()->GetCircuits();
	bChanged = false;
	for (i = 0; i < pcCircuits->NumCircuits(); i++)
	{
		pcCircuit = pcCircuits->Get(i);
		pCommand = FindLogicimPlaceCommand(&mpCommands, pcCircuit->GetTypeName(), true);
		if (pCommand.IsNotNull())
		{
			szText.Init();
			WritePlaceKeys(pCommand->GetKeyList(), &szText);
			if (!szText.Equals(pcCircuit->GetPlaceKeys()))
			{
				pcCircuit->SetPlaceKeys(szText.Text());
				bChanged = true;
			}
			szText.Kill();
		}
	}
	if (bChanged)
	{
		mpLogicimCircuit->GetEditor()->PushUndo(false);
		UpdateInfo();
	}
	return bChanged;
}


//////////////////////////////////////////////////////////////////////////
//
// Place.Subcircuit.<type name>: an instance of it, as Add Component would
// place it.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::PlaceSubcircuitCommand(CCommand* pcCommand)
{
	PlaceComponent(&pcCommand->GetName()[strlen(LOGICIM_PLACE_SUBCIRCUIT)], true);
}


//////////////////////////////////////////////////////////////////////////
//
// A project's keys for placing a subcircuit (see CCircuitView::
// SetPlaceKeys): "<context>:<keys>" separated by semicolons.  Keys
// without a context are over the circuit.
//
//////////////////////////////////////////////////////////////////////////
void ReadPlaceKeys(const char* szText, CCommandKeyList* pcKeys)
{
	CArrayChars	aszKeys;
	CChars		szContext;
	char*		sz;
	char*		szColon;
	size		i;

	aszKeys.Init();
	aszKeys.Split(StrEmpty(szText) ? "" : szText, ';');
	for (i = 0; i < aszKeys.NumElements(); i++)
	{
		sz = aszKeys.GetText(i);
		if (StrEmpty(sz))
		{
			continue;
		}
		szColon = strchr(sz, ':');
		szContext.Init();
		if (szColon != NULL)
		{
			szContext.Append(sz, szColon - sz);
		}
		else
		{
			szContext.Append(LOGICIM_CIRCUIT_CONTEXT);
		}
		pcKeys->Add(szContext.Text(), (szColon != NULL) ? &szColon[1] : sz);
		szContext.Kill();
	}
	aszKeys.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// As ReadPlaceKeys reads them, each with its context.
//
//////////////////////////////////////////////////////////////////////////
void WritePlaceKeys(CCommandKeyList* pcKeys, CChars* pszText)
{
	size	i;

	for (i = 0; i < pcKeys->NumKeys(); i++)
	{
		if (i > 0)
		{
			pszText->Append(";");
		}
		pszText->Append(pcKeys->GetContext(i));
		pszText->Append(":");
		pszText->Append(pcKeys->GetKeys(i));
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit chosen in the Subcircuits tree is edited at its top, fitted to the
// canvas: simulated on its own (see CCircuitEditor::Simulate), unless
// it's the circuit simulated, which keeps its simulation.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::SubcircuitSelected(void)
{
	CCircuitEditor*		pcEditor;
	const char*			szName;
	SCircuitPlace		sPlace;
	int32				iNode;

	if (mbListingSubcircuits)
	{
		return;
	}
	pcEditor = mpLogicimCircuit->GetEditor();
	iNode = mpSubcircuitTree->GetSelectedNode();
	szName = ((iNode != TREE_NO_NODE) && (pcEditor->GetCircuits() != NULL)) ? pcEditor->GetCircuits()->Get((size)mpSubcircuitTree->GetNodeData(iNode))->GetKey() : NULL;
	if (!StrEmpty(szName) && ((pcEditor->GetCircuit() == NULL) || (StringCompare(pcEditor->GetCircuit()->GetKey(), szName) != 0)))
	{
		sPlace.Init(szName, NULL);
		ShowPlace(&sPlace);
		sPlace.Kill();
	}
	UpdateInfo();
}


//////////////////////////////////////////////////////////////////////////
//
// Edits the subcircuit inside the instance as it's simulated there (see
// CCircuitEditor::EnterInstance), zoomed to fit.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::EnterSubcircuit(CComponentView* pcInstance)
{
	SCircuitPlace	sLeft;

	sLeft.Init();
	GetPlace(&sLeft);
	if (mpLogicimCircuit->GetEditor()->EnterInstance(pcInstance))
	{
		RecordLeft(&sLeft);
		ZoomToFit(false);
	}
	sLeft.Kill();
	UpdateInfo();
}


//////////////////////////////////////////////////////////////////////////
//
// Back to the circuit the instance entered is in, zoomed to fit.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::LeaveSubcircuit(void)
{
	SCircuitPlace	sLeft;

	sLeft.Init();
	GetPlace(&sLeft);
	if (mpLogicimCircuit->GetEditor()->LeaveInstance())
	{
		RecordLeft(&sLeft);
		ZoomToFit(false);
	}
	sLeft.Kill();
	UpdateInfo();
}


//////////////////////////////////////////////////////////////////////////
//
// Before the canvas's menu opens at a grid point: on a subcircuit
// instance it's selected and the menu enters it or edits its properties;
// on a switch that is simulated it's selected and the menu opens or closes
// the contact nearest to the point; elsewhere inside an instance it leaves it; otherwise the menu has no
// items and doesn't open.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::PrepareCanvasMenu(SFloat64Vec2 sGrid)
{
	CCircuitEditor*		pcEditor;
	CComponentView*		pcComponent;
	CChars				szText;
	size				uiContact;
	bool				bClosed;

	pcEditor = mpLogicimCircuit->GetEditor();
	mpCanvasMenu->RemoveAllItems();
	mpEnterItem = NULL;
	mpNewTabItem = NULL;
	mpPropertiesItem = NULL;
	mpSwitchItem = NULL;
	msMenuPosition = sGrid;
	if (pcEditor->IsEditing())
	{
		return;
	}

	pcComponent = pcEditor->GetComponentAt(sGrid);
	if ((pcComponent != NULL) && (pcComponent->GetCircuitInstanceView() != NULL))
	{
		pcEditor->SelectOnly(pcComponent);
		mpEnterItem = mpCanvasMenu->AddItem("Enter Sub-circuit");
		mpNewTabItem = mpCanvasMenu->AddItem("Open in New Tab");
		mpPropertiesItem = mpCanvasMenu->AddItem("Properties");
	}
	else if (pcEditor->GetSwitchAt(sGrid, &uiContact, &bClosed) != NULL)
	{
		pcEditor->SelectOnly(pcComponent);
		szText.Init(bClosed ? "Open Switch" : "Close Switch");
		if (pcComponent->NumPanelBits() > 1)
		{
			szText.Set(bClosed ? "Open Contact " : "Close Contact ");
			szText.Append(uiContact + 1);
		}
		mpSwitchItem = mpCanvasMenu->AddItem(szText.Text());
		mpPropertiesItem = mpCanvasMenu->AddItem("Properties");
		szText.Kill();
	}
	else if (pcEditor->IsInInstance())
	{
		mpCanvasMenu->AddItem(mpCommands->Find("Circuit.LeaveSubcircuit"));
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
Ptr<CMenuContainer> CLogicimWindowContent::GetCanvasMenu(void) const { return mpCanvasMenu; }


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::CanvasMenuItemClicked(CMenuItem* pcItem)
{
	CCircuitEditor*		pcEditor;

	pcEditor = mpLogicimCircuit->GetEditor();
	if (pcItem == &mpEnterItem)
	{
		EnterSubcircuit(pcEditor->GetSelection()->GetSingleComponent());
	}
	else if (pcItem == &mpNewTabItem)
	{
		OpenInstanceInNewTab(pcEditor->GetSelection()->GetSingleComponent());
	}
	else if (pcItem == &mpPropertiesItem)
	{
		EditProperties();
	}
	else if ((pcItem == &mpSwitchItem) && pcEditor->WorkSwitchAt(msMenuPosition))
	{
		mpWindow->RequestPaint();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The subcircuit Rename Subcircuit renames, asked for from eFrom (see
// ELogicimRenameFrom), by its key, in pszDest (initialised).  False if there's none.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::GetRenameTarget(ELogicimRenameFrom eFrom, CChars* pszDest)
{
	CCircuitEditor*							pcEditor;
	CCircuitView*							pcCircuit;
	CCircuitView*							pcTop;
	int32									iNode;
	size									i;
	SCircuitPlace							sPlace;
	CArrayTemplatePtr<CCircuitInstanceView>	apcPath;

	//The menus ask while the window is made, before there's a circuit or a tree.
	if (mpLogicimCircuit.IsNull() || mpSubcircuitTree.IsNull() || mpDock.IsNull() || (mpLogicimCircuit->GetEditor()->GetCircuits() == NULL))
	{
		return false;
	}
	pcEditor = mpLogicimCircuit->GetEditor();
	pcCircuit = NULL;
	if (eFrom == LRF_SubcircuitMenu)
	{
		pcCircuit = pcEditor->GetCircuits()->Get(msTreeMenuPlace.szCircuit.Text());
	}
	else if (eFrom == LRF_TabMenu)
	{
		for (i = 0; i < maTabPanes.NumElements(); i++)
		{
			if (&maTabPanes.Get(i) == &mpDock->GetMenuPane())
			{
				sPlace.Init();
				GetTabPlace(i, &sPlace);
				pcTop = pcEditor->GetCircuits()->Get(sPlace.szCircuit.Text());
				apcPath.Init();
				pcCircuit = ((pcTop != NULL) && !sPlace.szPath.Empty()) ? FindInstancePath(pcTop, sPlace.szPath.Text(), &apcPath) : pcTop;
				apcPath.Kill();
				sPlace.Kill();
				break;
			}
		}
	}
	else
	{
		//As IntelliJ's Rename in its Project view: the tree's selection while it has the keys.
		iNode = mpSubcircuitTree->GetSelectedNode();
		if ((mpWindow->GetFocus()->GetFocussedComponent() == &mpSubcircuitTree) && (iNode != TREE_NO_NODE))
		{
			pcCircuit = pcEditor->GetCircuits()->Get((size)mpSubcircuitTree->GetNodeData(iNode));
		}
		else
		{
			pcCircuit = pcEditor->GetCircuit();
		}
	}
	if (pcCircuit == NULL)
	{
		return false;
	}
	pszDest->Append(pcCircuit->GetKey());
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Rename Subcircuit (Shift+F6), from the Subcircuits tree's menu and from
// a tab's: its dialog for the subcircuit each says, at the next tick, as
// a dialog can't be shown from the input that asks for it.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::RenameFocussedSubcircuit(void) { QueueRenameSubcircuit(LRF_Focus); }
void CLogicimWindowContent::RenameMenuSubcircuit(void) { QueueRenameSubcircuit(LRF_SubcircuitMenu); }
void CLogicimWindowContent::RenameTabSubcircuit(void) { QueueRenameSubcircuit(LRF_TabMenu); }


void CLogicimWindowContent::QueueRenameSubcircuit(ELogicimRenameFrom eFrom)
{
	mszRenaming.Clear();
	if (GetRenameTarget(eFrom, &mszRenaming))
	{
		PostDialog(LDG_RenameSubcircuit);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Whether there's a subcircuit for each to rename.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::CanRenameFocussedSubcircuit(void)
{
	CChars	sz;
	bool	bCan;

	sz.Init();
	bCan = GetRenameTarget(LRF_Focus, &sz);
	sz.Kill();
	return bCan;
}


bool CLogicimWindowContent::CanRenameMenuSubcircuit(void)
{
	CChars	sz;
	bool	bCan;

	sz.Init();
	bCan = GetRenameTarget(LRF_SubcircuitMenu, &sz);
	sz.Kill();
	return bCan;
}


bool CLogicimWindowContent::CanRenameTabSubcircuit(void)
{
	CChars	sz;
	bool	bCan;

	sz.Init();
	bCan = GetRenameTarget(LRF_TabMenu, &sz);
	sz.Kill();
	return bCan;
}


//////////////////////////////////////////////////////////////////////////
//
// Move Subcircuit to its Own File, of the subcircuit Rename Subcircuit
// would rename from the same place.  A file's main circuit can't be moved.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::MoveFocussedSubcircuit(void) { QueueMoveSubcircuit(LRF_Focus); }
void CLogicimWindowContent::MoveMenuSubcircuit(void) { QueueMoveSubcircuit(LRF_SubcircuitMenu); }
void CLogicimWindowContent::MoveTabSubcircuit(void) { QueueMoveSubcircuit(LRF_TabMenu); }
bool CLogicimWindowContent::CanMoveFocussedSubcircuit(void) { return CanMoveSubcircuit(LRF_Focus); }
bool CLogicimWindowContent::CanMoveMenuSubcircuit(void) { return CanMoveSubcircuit(LRF_SubcircuitMenu); }
bool CLogicimWindowContent::CanMoveTabSubcircuit(void) { return CanMoveSubcircuit(LRF_TabMenu); }


void CLogicimWindowContent::QueueMoveSubcircuit(ELogicimRenameFrom eFrom)
{
	mszRenaming.Clear();
	if (GetRenameTarget(eFrom, &mszRenaming))
	{
		PostDialog(LDG_MoveSubcircuitToFile);
	}
}


bool CLogicimWindowContent::CanMoveSubcircuit(ELogicimRenameFrom eFrom)
{
	CCircuitView*	pcCircuit;

	pcCircuit = GetTargetCircuit(eFrom);
	return (pcCircuit != NULL) && (mpLogicimCircuit->GetEditor()->GetCircuits()->GetMain(pcCircuit->GetFile()) != pcCircuit);
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit Rename Subcircuit would rename from the same place, NULL for
// none.
//
//////////////////////////////////////////////////////////////////////////
CCircuitView* CLogicimWindowContent::GetTargetCircuit(ELogicimRenameFrom eFrom)
{
	CCircuitView*	pcCircuit;
	CChars			szKey;

	szKey.Init();
	pcCircuit = GetRenameTarget(eFrom, &szKey) ? mpLogicimCircuit->GetEditor()->GetCircuits()->Get(szKey.Text()) : NULL;
	szKey.Kill();
	return pcCircuit;
}


//////////////////////////////////////////////////////////////////////////
//
// Remove Included File, of the file of the subcircuit Rename Subcircuit
// would rename from the same place: the project no longer includes it, and
// its instances go (CCircuitEditor::RemoveInclude).  Undo brings them back,
// so it doesn't ask.  Only a file the project includes itself can be.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::RemoveFocussedInclude(void) { RemoveTargetInclude(LRF_Focus); }
void CLogicimWindowContent::RemoveMenuInclude(void) { RemoveTargetInclude(LRF_SubcircuitMenu); }
void CLogicimWindowContent::RemoveTabInclude(void) { RemoveTargetInclude(LRF_TabMenu); }
bool CLogicimWindowContent::CanRemoveFocussedInclude(void) { return CanRemoveInclude(LRF_Focus); }
bool CLogicimWindowContent::CanRemoveMenuInclude(void) { return CanRemoveInclude(LRF_SubcircuitMenu); }
bool CLogicimWindowContent::CanRemoveTabInclude(void) { return CanRemoveInclude(LRF_TabMenu); }


void CLogicimWindowContent::RemoveTargetInclude(ELogicimRenameFrom eFrom)
{
	CChars	szKey;

	szKey.Init();
	if (GetRenameTarget(eFrom, &szKey))
	{
		RemoveInclude(szKey.Text());
	}
	szKey.Kill();
}


bool CLogicimWindowContent::RemoveInclude(const char* szKey)
{
	RecordCircuitNames();
	if (!mpLogicimCircuit->GetEditor()->RemoveInclude(szKey))
	{
		return false;
	}
	UpdateInfo();
	return true;
}


bool CLogicimWindowContent::CanRemoveInclude(ELogicimRenameFrom eFrom)
{
	CCircuitView*	pcCircuit;

	pcCircuit = GetTargetCircuit(eFrom);
	return (pcCircuit != NULL) && mpLogicimCircuit->GetEditor()->GetCircuits()->CanRemoveInclude(pcCircuit->GetFile());
}


//////////////////////////////////////////////////////////////////////////
//
// The documents' tab menu gets Rename Subcircuit, Move Subcircuit to its
// Own File and Remove Included File, for the tab it's opened on (see CDockManager::GetMenuPane).
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::DocumentMenuCreated(Ptr<CMenuContainer> pMenu)
{
	pMenu->AddSeparator();
	pMenu->AddItem(mpCommands->Find("Document.RenameSubcircuit"));
	pMenu->AddItem(mpCommands->Find("Document.MoveSubcircuitToFile"));
	pMenu->AddItem(mpCommands->Find("Document.RemoveIncludedFile"));
}


//////////////////////////////////////////////////////////////////////////
//
// Rename Subcircuit's dialog: its name, selected so typing replaces it.
// A name that won't do keeps the dialog open, saying why under it.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowRenameSubcircuitDialog(void)
{
	CChars	szName;
	CChars	szReason;

	OTMallocHeld<CDialog>(mpDialog, mpWindow, &msDialogLook, "Rename Subcircuit");
	mpRenameName = mpDialog->AddTextField("Name", mpLogicimCircuit->GetEditor()->GetCircuits()->Get(mszRenaming.Text())->GetTypeName());
	OTMallocHeld<CLabel>(mpRenameReason, mpDialog->GetWindow(), msDialogLook.pcTheme->GetFont(), "");
	mpRenameReason->SetAlignment(CSH_Left, CSV_Center);
	mpDialog->AddEditor("", mpRenameReason);
	mpDialog->SetApprover(this, &CLogicimWindowContent::ApproveRenameSubcircuit);

	if (mpDialog->Show(LOGICIM_DIALOG_WIDTH))
	{
		szName.Init(mpRenameName->GetText());
		szReason.Init();
		if (!RenameSubcircuit(mszRenaming.Text(), szName.Text(), &szReason))
		{
			ShowMessage("Rename Subcircuit", szReason.Text());
		}
		szReason.Kill();
		szName.Kill();
	}

	mpRenameReason = NULL;
	mpRenameName = NULL;
	mpDialog = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// OK closes Rename Subcircuit's dialog only for a name it can be given.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::ApproveRenameSubcircuit(void)
{
	CChars	szReason;
	bool	bCan;

	szReason.Init();
	bCan = mpLogicimCircuit->GetEditor()->GetCircuits()->CanRename(mszRenaming.Text(), mpRenameName->GetText(), &szReason);
	mpRenameReason->SetText(szReason.Text());
	szReason.Kill();
	return bCan;
}


//////////////////////////////////////////////////////////////////////////
//
// Renames the subcircuit of the key szNewTypeName, as Rename Subcircuit's
// OK does: in the project (CCircuitEditor::RenameCircuit), a change undo
// takes back, and in the tabs, Back and Forward's places and its Place
// command, which keeps its keys (see FollowSubcircuitCommands).  False if
// it can't be, with why in pszReason (initialised, or NULL).
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::RenameSubcircuit(const char* szKey, const char* szNewTypeName, CChars* pszReason)
{
	CCircuitEditor*	pcEditor;
	bool			bResult;

	pcEditor = mpLogicimCircuit->GetEditor();
	if ((pcEditor->GetCircuits() == NULL) || !pcEditor->GetCircuits()->CanRename(szKey, szNewTypeName, pszReason))
	{
		return false;
	}
	//noinspection HelperBypassed: compares names, not paths, which IsSamePath compares as the system does.
	if (StringCompare(pcEditor->GetCircuits()->Get(szKey)->GetTypeName(), szNewTypeName) == 0)
	{
		return true;
	}
	RecordCircuitNames();
	bResult = pcEditor->RenameCircuit(szKey, szNewTypeName);
	UpdateInfo();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Keeps the circuits' keys as they are, before an undo, a redo, a rename
// or a move to a file, for the next UpdateInfo to see which circuits have
// others (FollowRenamedCircuit) before the tabs follow the circuits: the
// tabs and Back and Forward's places are outside the project, so undo
// can't put back their keys.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::RecordCircuitNames(void)
{
	maszCircuitNamesBefore.ReInit();
	if (mpLogicimCircuit->GetEditor()->GetCircuits() != NULL)
	{
		mpLogicimCircuit->GetEditor()->GetCircuits()->GetKeys(&maszCircuitNamesBefore);
	}
	mbCircuitNamesRecorded = true;
}


//////////////////////////////////////////////////////////////////////////
//
// The places in circuits recorded whose keys are others now
// (CCircuitViews::FollowKey) follow them, so their tabs stay open and Back
// and Forward still go there.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::FollowRenamedCircuit(void)
{
	CCircuitViews*	pcCircuits;
	size			i;
	const char*		szKey;

	if (!mbCircuitNamesRecorded)
	{
		return;
	}
	mbCircuitNamesRecorded = false;
	pcCircuits = mpLogicimCircuit->GetEditor()->GetCircuits();
	for (i = 0; (pcCircuits != NULL) && (i < maszCircuitNamesBefore.NumElements()); i++)
	{
		szKey = pcCircuits->FollowKey(&maszCircuitNamesBefore, maszCircuitNamesBefore.GetText(i));
		if ((szKey != NULL) && !maszCircuitNamesBefore.Get(i)->Equals(szKey))
		{
			RenamePlaces(maszCircuitNamesBefore.GetText(i), szKey);
		}
	}
	maszCircuitNamesBefore.ReInit();
}


//////////////////////////////////////////////////////////////////////////
//
// The places in the circuit of the key szKey, outside the project, are in
// that of szNewKey: the tabs not edited (the one edited is where the editor
// is), Back and Forward's, the trees' menu's and the component chosen
// last, if it was the subcircuit.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::RenamePlaces(const char* szKey, const char* szNewKey)
{
	size			i;
	SCircuitPlace*	psPlace;

	for (i = 0; i < maTabCanvases.NumElements(); i++)
	{
		psPlace = maTabCanvases.Get(i)->GetCircuitDraw()->GetOwnPlace();
		if ((psPlace != NULL) && psPlace->szCircuit.Equals(szKey))
		{
			psPlace->szCircuit.Set(szNewKey);
		}
	}
	mcHistory.RenameCircuit(szKey, szNewKey);
	if (msTreeMenuPlace.szCircuit.Equals(szKey))
	{
		msTreeMenuPlace.szCircuit.Set(szNewKey);
	}
	if (mszChooserSelected.Equals(szKey))
	{
		mszChooserSelected.Set(szNewKey);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// For checking: gives the keys to the part named, "subcircuits" (the
// Subcircuits tree) or "canvas" (the tab edited's).  False for another.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::FocusPart(const char* szPart)
{
	if (StringCompare(szPart, "subcircuits") == 0)
	{
		mpWindow->GetFocus()->SetFocus(mpSubcircuitTree);
		return mpWindow->GetFocus()->GetFocussedComponent() == &mpSubcircuitTree;
	}
	else if (StringCompare(szPart, "canvas") == 0)
	{
		mpWindow->GetFocus()->SetFocus(mpCircuit);
		return mpWindow->GetFocus()->GetFocussedComponent() == &mpCircuit;
	}
	return false;
}
