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
#include "BaseLib/StringHelper.h"
#include "StandardLib/Objects.h"
#include "StandardLib/ObjectReader.h"
#include "StandardLib/ObjectWriter.h"
#include "SupportLib/ColourARGB32.h"
#include "SupportLib/ImageColour.h"
#include "SupportLib/ImageColourConverter.h"
#include "SupportLib/ImageReader.h"
#include "SupportLib/TrueTypeFont.h"
#include "SupportLib/TrueTypeFontFactory.h"
#include "WindowLib/JewelColours.h"
#include "WindowLib/JewelTheme.h"
#include "WindowLib/ClearCanvasDraw.h"
#include "WindowLib/FillContainer.h"
#include "WindowLib/RoundedBoxCanvasDraw.h"
#include "LogicimComponentChooser.h"
#include "WindowLib/FileChooser.h"
#include "LogicimLib/ComponentProperties.h"
#include "MicroprocessorLib/LongTime.h"
#include "KicadImporterLib/KicadSchemBoardFiles.h"
#include "LogicimWindowContent.h"
#include "LogicimWindowContentInternal.h"


//The import's dialogs' titles, as its commands are called.
#define LOGICIM_IMPORT_TITLE			"Import KiCad Schematic"
#define LOGICIM_CONVERT_TITLE			"Convert Again from KiCad"
#define LOGICIM_CONVERT_FOLDER_TITLE	"Convert Folder Again from KiCad"


//The project file chooser's Files of Type, Logicim's files first as its file chooser's filter is.
static SFileChooserType gasProjectFileTypes[] =
{
	{ "Logicim Projects (*.xml)", "xml" },
	{ "All Files", NULL },
};


//The KiCad schematic chooser's Files of Type.
static SFileChooserType gasKicadFileTypes[] =
{
	{ "KiCad Schematics (*.kicad_sch)", "kicad_sch" },
	{ "All Files", NULL },
};


//////////////////////////////////////////////////////////////////////////
//
// eDialog is shown from a call posted to the window: not from the key
// or click that asked for it, nor from a tick (CWindow::ShowModal).
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::PostDialog(ELogicimDialog eDialog)
{
	mpsData->eDialog = eDialog;
	mpWindow->Post(this, &CLogicimWindowContent::ShowPendingDialog);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowPendingDialog(void)
{
	ELogicimDialog	eDialog;

	eDialog = mpsData->eDialog;
	mpsData->eDialog = LDG_None;
	if (eDialog != LDG_None)
	{
		ShowDialog(eDialog);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// LOGICIM_IMPORT's schematic imported and zoomed to fit, once the window
// is laid out; LOGICIM_VIEW="x,y,size" shows the square of grid units
// about x, y instead, for scripted checks.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ImportAtStartup(void)
{
	CChars			szImport;
	SFloat64Vec2	sCentre;
	SFloat64Bounds	sBox;
	float64			fSize;

	if (mszStartupImport.Empty())
	{
		return;
	}
	szImport.Init(mszStartupImport.Text());
	mszStartupImport.Set("");
	ImportKicadSchematic(szImport.Text());
	szImport.Kill();

	if ((getenv("LOGICIM_VIEW") != NULL) && (sscanf(getenv("LOGICIM_VIEW"), "%lf,%lf,%lf", &sCentre.x, &sCentre.y, &fSize) == 3))
	{
		sBox.Init(SFloat64Vec2(sCentre.x - fSize / 2, sCentre.y - fSize / 2), SFloat64Vec2(sCentre.x + fSize / 2, sCentre.y + fSize / 2));
		mpCircuit->GetCircuitDraw()->ZoomToFit(&sBox);
		ShowZoom();
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowDialog(ELogicimDialog eDialog)
{
	if (eDialog == LDG_Properties)
	{
		ShowPropertiesDialog();
	}
	else if (eDialog == LDG_NewSubcircuit)
	{
		ShowNewSubcircuitDialog();
	}
	else if (eDialog == LDG_RenameSubcircuit)
	{
		ShowRenameSubcircuitDialog();
	}
	else if (eDialog == LDG_AddSubcircuitFromFile)
	{
		ShowAddSubcircuitFromFileDialog();
	}
	else if (eDialog == LDG_MoveSubcircuitToFile)
	{
		ShowMoveSubcircuitDialog();
	}
	else if (eDialog == LDG_NewSimulation)
	{
		ShowNewSimulationDialog();
	}
	else if (eDialog == LDG_SelectZoom)
	{
		ShowSelectZoomDialog();
	}
	else if (eDialog == LDG_ChooseComponent)
	{
		ShowComponentChooser();
	}
	else if (eDialog == LDG_NewProject)
	{
		if (AskToSaveProject())
		{
			NewProject();
		}
	}
	else if (eDialog == LDG_LoadProject)
	{
		if (AskToSaveProject())
		{
			ShowProjectDialog(false);
		}
	}
	else if (eDialog == LDG_SaveProject)
	{
		ShowProjectDialog(true);
	}
	else if (eDialog == LDG_ImportKicadSchematic)
	{
		if (AskToSaveProject())
		{
			ShowImportKicadDialog();
		}
	}
	else if (eDialog == LDG_ConvertAgain)
	{
		ConvertAgain();
	}
	else if (eDialog == LDG_CheckFolder)
	{
		ShowCheckFolderDialog();
	}
	else if (eDialog == LDG_MarkFault)
	{
		ShowMarkFaultDialog();
	}
	else if ((eDialog == LDG_NewTest) || (eDialog == LDG_RenameTest))
	{
		ShowTestNameDialog(eDialog == LDG_NewTest);
	}
	else if ((eDialog == LDG_AddTestColumn) || (eDialog == LDG_ChangeTestColumn))
	{
		ShowTestColumnDialog(eDialog == LDG_AddTestColumn);
	}
	else if (eDialog == LDG_RunFolderTests)
	{
		ShowRunFolderTestsDialog();
	}
	else if (eDialog == LDG_BrowseTestPart)
	{
		ShowBrowseTestPartDialog();
	}
	else if (eDialog == LDG_ConvertFolder)
	{
		if (AskToSaveProject())
		{
			ShowConvertFolderDialog();
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The property's value from its editor (see AddPropertyEditor).
//
//////////////////////////////////////////////////////////////////////////
static void ReadLogicimPropertyEditor(SComponentProperty* psProperty, int iEditor, CArray<CTextField>* paTextFields, CArray<CCheckBox>* paCheckBoxes, CArray<CComboBox>* paComboBoxes)
{
	switch (psProperty->eType)
	{
	case CPT_Boolean:
		psProperty->szValue.Set(paCheckBoxes->Get(iEditor)->IsTicked() ? "true" : "false");
		break;
	case CPT_Choice:
		psProperty->szValue.Set(paComboBoxes->Get(iEditor)->GetSelectedText());
		break;
	case CPT_Divider:
		break;
	default:
		psProperty->szValue.Set(paTextFields->Get(iEditor)->GetText());
		break;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Logicim's property editor dialog for the hovered or selected component,
// as its ReflectivePropertiesPanel: its rotation, then an editor for each
// of its properties (see CComponentProperties) in order, a text field for
// text and numbers (a number's unit after its label), a check box for a
// yes or no, a combo box for a choice, and a divider for a divider.  OK
// replaces the component with one made from them.  Nothing to edit shows
// nothing.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowPropertiesDialog(void)
{
	const char*				aszRotations[] = { "North", "East", "South", "West" };
	CCircuitEditor*			pcEditor;
	CComponentView*			pcComponent;
	CComponentProperties	cProperties;
	Ptr<CComboBox>			pRotation;
	Ptr<CCheckBox>			pMirrored;
	CArray<CTextField>		aTextFields;
	CArray<CCheckBox>		aCheckBoxes;
	CArray<CComboBox>		aComboBoxes;
	CArrayInt				aiEditors;  //Each property's editor in its type's array, -1 for a divider.
	CChars					sz;
	size					i;
	ERotation				eRotation;

	pcEditor = mpLogicimCircuit->GetEditor();
	pcComponent = pcEditor->GetPropertiesComponent();
	if (pcComponent == NULL)
	{
		return;
	}
	cProperties.Init();
	pcEditor->GetProperties(pcComponent, &cProperties);

	sz.Init(pcComponent->GetType());
	sz.Append(" Properties");
	OTMallocHeld<CDialog>(mpDialog, mpWindow, &msDialogLook, sz.Text());
	sz.Kill();

	aTextFields.Init();
	aCheckBoxes.Init();
	aComboBoxes.Init();
	aiEditors.Init();
	pRotation = mpDialog->AddComboBox("Rotation", aszRotations, 4, pcComponent->GetRotation() - ROT_North);
	pMirrored = mpDialog->AddCheckBox("Mirrored", pcComponent->IsMirrored());
	for (i = 0; i < cProperties.NumProperties(); i++)
	{
		aiEditors.Add(AddPropertyEditor(&cProperties, cProperties.Get(i), &aTextFields, &aCheckBoxes, &aComboBoxes));
	}

	if (mpDialog->Show(LOGICIM_DIALOG_WIDTH))
	{
		for (i = 0; i < cProperties.NumProperties(); i++)
		{
			ReadLogicimPropertyEditor(cProperties.Get(i), aiEditors.GetValue(i), &aTextFields, &aCheckBoxes, &aComboBoxes);
		}
		eRotation = (ERotation)(ROT_North + pRotation->GetSelected());
		pcEditor->SetProperties(pcComponent, &cProperties, eRotation, pMirrored->IsTicked());
	}

	pRotation = NULL;
	pMirrored = NULL;
	aiEditors.Kill();
	aComboBoxes.Kill();
	aCheckBoxes.Kill();
	aTextFields.Kill();
	mpDialog = NULL;
	cProperties.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Adds the property's editor to the dialog and to its type's array.
// Returns its index in that array, -1 for a divider.
//
//////////////////////////////////////////////////////////////////////////
int CLogicimWindowContent::AddPropertyEditor(CComponentProperties* pcProperties, SComponentProperty* psProperty, CArray<CTextField>* paTextFields, CArray<CCheckBox>* paCheckBoxes, CArray<CComboBox>* paComboBoxes)
{
	Ptr<CComboBox>	pComboBox;
	CChars			sz;
	size			j;
	int				iEditor;

	switch (psProperty->eType)
	{
	case CPT_Boolean:
		iEditor = (int)paCheckBoxes->NumElements();
		paCheckBoxes->Add(mpDialog->AddCheckBox(psProperty->szLabel.Text(), psProperty->szValue.Equals("true")));
		return iEditor;
	case CPT_Choice:
		pComboBox = OTMalloc<CComboBox>(mpDialog->GetWindow(), msDialogLook.pcTheme);
		for (j = 0; j < psProperty->aszChoices.NumElements(); j++)
		{
			pComboBox->AddItem(psProperty->aszChoices.GetText(j));
		}
		pComboBox->Select((int32)pcProperties->GetChoice(psProperty->szName.Text(), 0));
		pComboBox->SetAlignment(CSH_Stretch, CSV_Center);
		mpDialog->AddEditor(psProperty->szLabel.Text(), pComboBox);
		iEditor = (int)paComboBoxes->NumElements();
		paComboBoxes->Add(pComboBox);
		pComboBox = NULL;
		return iEditor;
	case CPT_Divider:
		mpDialog->AddDivider(psProperty->szLabel.Text());
		return -1;
	default:
		sz.Init(psProperty->szLabel);
		if (!psProperty->szUnit.Empty())
		{
			sz.Append(" (");
			sz.Append(psProperty->szUnit);
			sz.Append(")");
		}
		iEditor = (int)paTextFields->NumElements();
		paTextFields->Add(mpDialog->AddTextField(sz.Text(), psProperty->szValue.Text()));
		sz.Kill();
		return iEditor;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// New Subcircuit's dialog: OK with a name makes the subcircuit
// (NewSubcircuit), or says why it can't.  OK with none does nothing.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowNewSubcircuitDialog(void)
{
	Ptr<CTextField>		pName;
	CChars				szName;
	CChars				szReason;

	OTMallocHeld<CDialog>(mpDialog, mpWindow, &msDialogLook, "New Subcircuit");
	pName = mpDialog->AddTextField("Name", "");

	if (mpDialog->Show(LOGICIM_DIALOG_WIDTH))
	{
		szName.Init(pName->GetText());
		szReason.Init();
		if (!szName.Empty() && !NewSubcircuit(szName.Text(), &szReason))
		{
			ShowMessage("New Subcircuit", szReason.Text());
		}
		szReason.Kill();
		szName.Kill();
	}

	pName = NULL;
	mpDialog = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Makes the subcircuit szName, as New Subcircuit's OK does, edited and
// simulated on its own: a change undo takes back
// (CCircuitEditor::NewCircuit), in the file of the circuit edited.
// False, with why in pszReason (initialised), if that file already has one
// of that name or it has none.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::NewSubcircuit(const char* szName, CChars* pszReason)
{
	CCircuitEditor*	pcEditor;

	pcEditor = mpLogicimCircuit->GetEditor();
	if (StrEmpty(szName))
	{
		pszReason->Append("A subcircuit needs a name.");
		return false;
	}
	if (pcEditor->GetCircuits()->Get(pcEditor->GetCircuit()->GetFile(), szName) != NULL)
	{
		pszReason->Append("There is already a subcircuit called ");
		pszReason->Append(szName);
		pszReason->Append('.');
		return false;
	}
	if (pcEditor->NewCircuit(szName) == NULL)
	{
		pszReason->Append("The subcircuit couldn't be made.");
		return false;
	}
	UpdateInfo();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// szMessage told in a dialog with only OK, with szItems' lines, if it's
// given, as a list under it.  Show it from a tick (after another dialog,
// say), not from input.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowMessage(const char* szTitle, const char* szMessage, const char* szItems)
{
	CChars		szLines;
	CArrayChars	aszLines;
	size		i;

	OTMallocHeld<CMessageDialog>(mpMessageDialog, mpWindow, &msDialogLook, szTitle, szMessage);
	if (!StrEmpty(szItems))
	{
		szLines.Init(szItems);
		aszLines.Init();
		szLines.SplitLines(&aszLines);
		for (i = 0; i < aszLines.NumElements(); i++)
		{
			if (!StrEmpty(aszLines.GetText(i)))
			{
				mpMessageDialog->AddItem(aszLines.GetText(i));
			}
		}
		aszLines.Kill();
		szLines.Kill();
	}
	mpMessageDialog->GetDialog()->SetCancelCaption(NULL);
	mpMessageDialog->Show();
	mpMessageDialog = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Named like Logicim's: the top subcircuit and a count.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowNewSimulationDialog(void)
{
	Ptr<CTextField>		pName;
	CChars				szDefault;
	const char*			szName;

	szDefault.Init("Top ");
	szDefault.Append(GetEditedCircuitName());
	szDefault.Append(" ");
	szDefault.Append(miSimulationCount + 1);

	OTMallocHeld<CDialog>(mpDialog, mpWindow, &msDialogLook, "New Simulation");
	pName = mpDialog->AddTextField("Name", szDefault.Text());
	szDefault.Kill();

	if (mpDialog->Show(LOGICIM_DIALOG_WIDTH))
	{
		szName = pName->GetText();
		if (szName[0] != '\0')
		{
			miSimulationCount++;
			mszSimulationName.Set(szName);
			UpdateInfo();
		}
	}

	pName = NULL;
	mpDialog = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The zoom as a factor, 1 for 100%, about the middle of the canvas.  Text
// that isn't a number leaves the zoom as it is; a number is kept between
// the least and most zoom.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowSelectZoomDialog(void)
{
	Ptr<CTextField>		pZoom;
	Ptr<CCircuitCanvasDraw>	pDraw;
	CChars				szZoom;
	const char*			szText;
	char*				szEnd;
	float64				fZoom;

	pDraw = mpCircuit->GetCircuitDraw();
	szZoom.Init();
	AppendTenths(&szZoom, pDraw->GetZoom());
	OTMallocHeld<CDialog>(mpDialog, mpWindow, &msDialogLook, "Select Zoom");
	pZoom = mpDialog->AddTextField("Zoom (1 is 100%)", szZoom.Text());
	szZoom.Kill();

	if (mpDialog->Show(LOGICIM_DIALOG_WIDTH))
	{
		szText = pZoom->GetText();
		fZoom = strtod(szText, &szEnd);
		while (*szEnd == ' ')
		{
			szEnd++;
		}
		if ((szEnd != szText) && (*szEnd == '\0') && (fZoom > 0))
		{
			pDraw->ZoomAroundCentre((float32)fZoom);
			ShowZoom();
		}
	}

	pZoom = NULL;
	mpDialog = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The component chosen is placed (see PlaceComponent).  The chooser opens
// again on the library of the component last chosen.  Shortcuts given in
// it are kept, whether or not a component was chosen.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowComponentChooser(void)
{
	char*	szChosen;
	bool	bSubcircuit;

	OTMallocHeld<CLogicimComponentChooser>(mpComponentChooser, mpWindow, &msDialogLook, &mpLogicimCircuit, mszChooserSelected.Text(), &mpCommands, mpWindow->GetComponentInput());
	if (mpComponentChooser->Show())
	{
		szChosen = mpComponentChooser->GetChosen(&bSubcircuit);
		mszChooserSelected.Set(szChosen);
		PlaceComponent(szChosen, bSubcircuit);
	}
	if (mpComponentChooser->KeysChanged())
	{
		KeepKeymap();
	}
	mpComponentChooser = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// A component (szName its XML name) or a subcircuit (its type's name)
// follows the pointer to be placed, from the middle of the circuit if the
// pointer has never been over it.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::PlaceComponent(const char* szName, bool bSubcircuit)
{
	CCircuitEditor*	pcEditor;
	SFloat64Vec2	sScreen;
	SFloat64Vec2	sGrid;
	SInt32Vec2		sSize;

	pcEditor = mpLogicimCircuit->GetEditor();
	if (bSubcircuit ? pcEditor->StartPlaceSubcircuit(szName) : pcEditor->StartPlaceComponent(szName))
	{
		return;
	}
	sSize = mpCircuit->GetActualSize();
	sScreen.Init(sSize.x / 2, sSize.y / 2);
	mpCircuit->GetCircuitDraw()->GetViewport()->ScreenToGrid(&sGrid, &sScreen);
	pcEditor->PointerMoved(sGrid);
	if (bSubcircuit)
	{
		pcEditor->StartPlaceSubcircuit(szName);
	}
	else
	{
		pcEditor->StartPlaceComponent(szName);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Asks for the project file to load or save with Logicim's file chooser,
// starting on GetProjectDialogStart's.  False if it was cancelled, or
// the file couldn't be loaded or saved.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::ShowProjectDialog(bool bSave)
{
	bool	bResult;

	bResult = false;
	OTMallocHeld<CFileChooser>(mpFileChooser, mpWindow, &msDialogLook, bSave ? "Save Project" : "Load Project", bSave, GetProjectDialogStart(bSave), gasProjectFileTypes, sizeof(gasProjectFileTypes) / sizeof(SFileChooserType), mapIcons.Get(LA_LoadProject), mpFileIcon);
	if (mpFileChooser->Show())
	{
		if (bSave)
		{
			bResult = SaveProjectAsking(mpFileChooser->GetChosen());
		}
		else
		{
			bResult = LoadProject(mpFileChooser->GetChosen());
		}
	}
	mpFileChooser = NULL;
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// The file chosen with Logicim's file chooser, starting on szStart, into
// pszChosen (initialised), empty if it was cancelled.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ChooseSubcircuitFile(const char* szTitle, bool bSave, const char* szStart, CChars* pszChosen)
{
	OTMallocHeld<CFileChooser>(mpFileChooser, mpWindow, &msDialogLook, szTitle, bSave, szStart, gasProjectFileTypes, sizeof(gasProjectFileTypes) / sizeof(SFileChooserType), mapIcons.Get(LA_LoadProject), mpFileIcon);
	if (mpFileChooser->Show())
	{
		pszChosen->Set(mpFileChooser->GetChosen());
	}
	mpFileChooser = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Add Subcircuit from File: the project file chosen is included and its
// main circuit follows the pointer to be placed.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowAddSubcircuitFromFileDialog(void)
{
	CChars	szFilename;
	CChars	szReason;

	szFilename.Init();
	ChooseSubcircuitFile("Add Subcircuit from File", false, GetProjectDialogStart(true), &szFilename);
	szReason.Init();
	if (!szFilename.Empty())
	{
		AddSubcircuitFromFile(szFilename.Text(), &szReason);
		if (!szReason.Empty())
		{
			ShowMessage("Add Subcircuit from File", szReason.Text());
		}
	}
	szReason.Kill();
	szFilename.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Has the file of the circuit edited include the file, and places its main
// circuit (see PlaceComponent).  False if it can't be; why, or what is
// missing from one that can, in pszReason (initialised).
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::AddSubcircuitFromFile(const char* szFilename, CChars* pszReason)
{
	CCircuitEditor*	pcEditor;
	CCircuitView*	pcCircuit;
	CArrayChars*	paszMessages;
	size			i;

	pcEditor = mpLogicimCircuit->GetEditor();
	pcCircuit = pcEditor->IncludeFile(szFilename, mpLogicimCircuit->GetFilename());
	paszMessages = pcEditor->GetCircuits()->GetMessages();
	for (i = 0; i < paszMessages->NumElements(); i++)
	{
		pszReason->Append((i > 0) ? "  " : "");
		pszReason->Append(paszMessages->GetText(i));
	}
	if (pcCircuit != NULL)
	{
		PlaceComponent(pcCircuit->GetKey(), true);
	}
	UpdateInfo();
	return pcCircuit != NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Move Subcircuit to its Own File: asks for the file, offering one of the
// subcircuit's name beside the project's.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowMoveSubcircuitDialog(void)
{
	CChars		szStart;
	CChars		szFilename;
	CChars		szReason;
	CFileUtil	cFileUtil;

	szStart.Init(GetProjectDialogStart(true));
	if (!szStart.Empty())
	{
		cFileUtil.RemoveLastFromPath(&szStart);
		szStart.Append(FILE_SEPARATOR);
	}
	szStart.Append(mpLogicimCircuit->GetEditor()->GetCircuits()->Get(mszRenaming.Text())->GetTypeName());
	szStart.Append(".xml");
	szFilename.Init();
	ChooseSubcircuitFile("Move Subcircuit to its Own File", true, szStart.Text(), &szFilename);
	szStart.Kill();
	szReason.Init();
	if (!szFilename.Empty() && !MoveSubcircuitToFile(mszRenaming.Text(), szFilename.Text(), &szReason))
	{
		ShowMessage("Move Subcircuit to its Own File", szReason.Text());
	}
	szReason.Kill();
	szFilename.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Moves the subcircuit of the key to the file, which the next save of the
// project writes (CCircuitEditor::MoveCircuitToFile), its tabs with it.
// False if it can't be, with why in pszReason (initialised).
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::MoveSubcircuitToFile(const char* szKey, const char* szFilename, CChars* pszReason)
{
	CCircuitEditor*	pcEditor;

	pcEditor = mpLogicimCircuit->GetEditor();
	if (!pcEditor->GetCircuits()->CanMoveToFile(szKey, szFilename, mpLogicimCircuit->GetFilename(), pszReason))
	{
		return false;
	}
	RecordCircuitNames();
	if (pcEditor->MoveCircuitToFile(szKey, szFilename) == NULL)
	{
		pszReason->Append("The subcircuit couldn't be moved.");
		return false;
	}
	UpdateInfo();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Before the project is closed (New, Load or Import, or a recent project
// loaded): if it has changes, asks whether to save them.  Save saves it
// (to its file, or asks for one if it hasn't one), Don't Save drops them;
// Cancel, or a save that didn't happen, leaves the project open.  True if
// the project can be closed.  Show it from a tick, not from input.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::AskToSaveProject(void)
{
	CFileUtil	cFileUtil;
	CChars		szMessage;
	CChars		szName;
	CChars		szClicked;
	const char*	szFilename;
	bool		bSave;

	if (!mpLogicimCircuit->IsModified())
	{
		return true;
	}

	szFilename = mpLogicimCircuit->GetFilename();
	szMessage.Init("Save changes to ");
	if (StrEmpty(szFilename))
	{
		szMessage.Append("the new project?");
	}
	else
	{
		szName.Init();
		cFileUtil.GetFileName(&szName, szFilename);
		szMessage.Append(szName);
		szMessage.Append('?');
		szName.Kill();
	}
	OTMallocHeld<CMessageDialog>(mpMessageDialog, mpWindow, &msDialogLook, "Save Changes", szMessage.Text());
	szMessage.Kill();
	mpMessageDialog->GetDialog()->SetOKCaption("Save");
	mpMessageDialog->GetDialog()->AddExtraButton("Don't Save");
	bSave = mpMessageDialog->Show();
	szClicked.Init(mpMessageDialog->GetClicked());
	mpMessageDialog = NULL;

	if (bSave)
	{
		szClicked.Kill();
		szFilename = mpLogicimCircuit->GetFilename();
		if (StrEmpty(szFilename))
		{
			return ShowProjectDialog(true);
		}
		szName.Init(szFilename);
		bSave = SaveProjectAsking(szName.Text());
		szName.Kill();
		return bSave;
	}
	bSave = szClicked.Equals("Don't Save");
	szClicked.Kill();
	return bSave;
}


//////////////////////////////////////////////////////////////////////////
//
// Save offers the project's own file; Load opens on the project last
// loaded, as does Save when the project hasn't a file.
//
//////////////////////////////////////////////////////////////////////////
const char* CLogicimWindowContent::GetProjectDialogStart(bool bSave)
{
	if (bSave && !StrEmpty(mpLogicimCircuit->GetFilename()))
	{
		return mpLogicimCircuit->GetFilename();
	}
	return mcSettings.GetProjectLoad();
}


//////////////////////////////////////////////////////////////////////////
//
// File, New Project: the old project is closed and an empty one, without
// a file, is edited in its place.  Where Load Project opens, and the
// recent projects, aren't changed.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::NewProject(void)
{
	bool	bResult;

	bResult = mpLogicimCircuit->NewProject();
	if (bResult)
	{
		gcLogger.Info("New project.");
		CloseExtraTabs();
		mcHistory.Clear();
		Zoom(1.0f);
	}
	UpdateInfo();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// What loading the project's files had to say (see CCircuitViews::
// GetMessages): a file that isn't there, or a subcircuit's pin that has
// gone.  In a dialog, or printed with no window shown.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowLoadMessages(void)
{
	CArrayChars*	paszMessages;
	CChars			szItems;
	size			i;

	paszMessages = mpLogicimCircuit->GetEditor()->GetCircuits()->GetMessages();
	if (paszMessages->NumElements() == 0)
	{
		return;
	}
	szItems.Init();
	for (i = 0; i < paszMessages->NumElements(); i++)
	{
		szItems.Append(paszMessages->GetText(i));
		szItems.Append('\n');
	}
	if (mpWindow->IsShown())
	{
		ShowMessage("Load Project", "The files the project includes aren't as they were when it was saved:", szItems.Text());
	}
	else
	{
		printf("Load messages:\n%s", szItems.Text());
	}
	szItems.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// As Load Project does with the file chosen: Load Project opens on it
// from now on, if it was loaded.  Call it from a tick, as it can show a
// dialog.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::LoadProject(const char* szFilename)
{
	bool	bResult;

	bResult = mpLogicimCircuit->Load(szFilename);
	if (bResult)
	{
		RestoreTabs();
		mcHistory.Clear();
		mcSettings.SetProjectLoad(szFilename);
		mcSettings.AddRecent(szFilename);
		ShowRecentMenu();
		gcLogger.Info2("Loaded [", szFilename, "].", NULL);
	}
	UpdateInfo();
	if (bResult)
	{
		ShowLoadMessages();
		ShowKicadChanges();
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// If something else has written an included file that this project's
// circuits would be saved in, asks what to do.  Overwrite saves over it;
// Skip saves the rest, leaving the project with changes still to save.
// False for Cancel.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::AskToOverwriteFiles(bool* pbOverwrite)
{
	CArrayProjectFilePtr	apsChanged;
	CArrayProjectFilePtr	apsOnDisk;
	bool					bSave;
	size					i;

	*pbOverwrite = false;
	apsChanged.Init();
	apsOnDisk.Init();
	mpLogicimCircuit->GetEditor()->GetChangedFiles(&apsChanged, &apsOnDisk);
	bSave = true;
	if (!apsOnDisk.IsEmpty())
	{
		OTMallocHeld<CMessageDialog>(mpMessageDialog, mpWindow, &msDialogLook, "Save Project", "These files were changed here, and by something else since they were loaded.  Overwrite them, or skip them and save the rest?");
		for (i = 0; i < apsOnDisk.NumElements(); i++)
		{
			mpMessageDialog->AddItem(apsOnDisk.GetPtr(i)->szPath.Text());
		}
		mpMessageDialog->GetDialog()->SetOKCaption("Overwrite");
		mpMessageDialog->GetDialog()->AddExtraButton("Skip");
		*pbOverwrite = mpMessageDialog->Show();
		//noinspection HelperBypassed: compares a button's caption, not a path, which IsSamePath compares as the system does.
		bSave = *pbOverwrite || (StringCompare(mpMessageDialog->GetClicked(), "Skip") == 0);
		mpMessageDialog = NULL;
	}
	apsOnDisk.Kill();
	apsChanged.Kill();
	return bSave;
}


//////////////////////////////////////////////////////////////////////////
//
// SaveProject, asking first about files something else has written.
// False if it was cancelled there.  Call it from a tick.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::SaveProjectAsking(const char* szFilename)
{
	CChars	szName;
	bool	bOverwrite;
	bool	bResult;

	szName.Init(szFilename);
	bResult = AskToOverwriteFiles(&bOverwrite) && SaveProject(szName.Text(), bOverwrite);
	szName.Kill();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// As Save Project does with the file chosen.  Where Load Project opens
// isn't changed.  Included files that something else has written are only
// written with bOverwrite.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::SaveProject(const char* szFilename, bool bOverwrite)
{
	bool	bResult;

	StoreTabs();
	bResult = mpLogicimCircuit->Save(szFilename, bOverwrite);
	if (bResult)
	{
		mcSettings.AddRecent(szFilename);
		ShowRecentMenu();
		gcLogger.Info2("Saved [", szFilename, "].", NULL);
	}
	UpdateInfo();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Where the user last loaded and imported from, and the recent projects,
// from the user's own files (none for a scripted run, see
// GetLogicimSettingsFile).
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ReadSettings(void)
{
	CChars		szFile;
	CFileUtil	cFileUtil;

	GetLogicimSettingsFile(&szFile);
	mcSettings.Read(szFile.Text());
	szFile.Kill();
	GetLogicimRecentFile(&szFile);
	mcSettings.ReadRecent(szFile.Text());
	szFile.Kill();
	ShowRecentMenu();

	//The window and its tool windows as they were left; the window takes its place and size as it's shown.
	GetLogicimLayoutFile(&szFile);
	mszLayoutFile.Set(szFile.Text());
	szFile.Kill();
	if (!mszLayoutFile.Empty() && cFileUtil.Exists(mszLayoutFile.Text()) && !mpDock->LoadLayout(mszLayoutFile.Text()))
	{
		gcLogger.Warning2(__METHOD__, " Layout [", mszLayoutFile.Text(), "] couldn't be read: the tool windows start where they do.", NULL);
		ResetLayout();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The window and its tool windows, written for next time (as LogiCim
// closes).  True if they were, or nothing is kept.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::SaveLayout(void)
{
	CFileUtil	cFileUtil;

	if (mszLayoutFile.Empty())
	{
		return true;
	}
	cFileUtil.TouchDir(mszLayoutFile.Text(), true);
	if (!mpDock->SaveLayout(mszLayoutFile.Text()))
	{
		return gcLogger.Error2(__METHOD__, " Layout [", mszLayoutFile.Text(), "] couldn't be written.", NULL);
	}
	return true;
}


//The keymap's groups, in the order Settings' Keymap shows them: the part of a command's name before its dot and what's
//shown.
static SKeymapGroup	gasLogicimKeymapGroups[] =
{
	{ "File", "File" },
	{ "Edit", "Edit" },
	{ "View", "View" },
	{ "Simulation", "Simulation" },
	{ "Place", "Place" },
	{ "Circuit", "Circuit" },
	{ "Window", "Window" },
};


//////////////////////////////////////////////////////////////////////////
//
// The keys the user changed, from their file (none for a scripted run,
// see GetLogicimSettingsFile), before the commands' keys are bound.  One
// that can't be read is said, and the commands keep their own keys.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ReadKeymap(void)
{
	CFileUtil	cFileUtil;

	mszKeymapFile.Kill();
	GetLogicimKeymapFile(&mszKeymapFile);
	if (!mszKeymapFile.Empty() && cFileUtil.Exists(mszKeymapFile.Text()) && !mpCommands->ReadKeys(mszKeymapFile.Text()))
	{
		gcLogger.Warning2(__METHOD__, " Keymap [", mszKeymapFile.Text(), "] couldn't be read: the default keys are used.", NULL);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// File, Settings: a dialog can't be shown from the keys or a menu item's
// input action, so it's shown at the next tick.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::RequestSettings(void)
{
	mpWindow->Post(this, &CLogicimWindowContent::ShowSettingsDialog);
}


//////////////////////////////////////////////////////////////////////////
//
// Settings' Keymap (WindowLib's CKeymapPage) on pDialog, with LogiCim's
// commands in their menus' groups.
//
//////////////////////////////////////////////////////////////////////////
Ptr<CKeymapPage> CLogicimWindowContent::CreateKeymapPage(Ptr<CSettingsDialog> pDialog)
{
	return OTMalloc<CKeymapPage>(pDialog->GetDialog(), mpCommands, mpWindow->GetComponentInput(), gasLogicimKeymapGroups, sizeof(gasLogicimKeymapGroups) / sizeof(gasLogicimKeymapGroups[0]));
}


//////////////////////////////////////////////////////////////////////////
//
// File, Settings, as IntelliJ IDEA's: its Keymap page.  What OK keeps
// applies now, and is written for next time.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowSettingsDialog(void)
{
	bool	bOK;

	OTMallocHeld<CSettingsDialog>(mpSettingsDialog, mpWindow, &msDialogLook);
	mpSettingsDialog->AddPage(CreateKeymapPage(mpSettingsDialog));
	bOK = mpSettingsDialog->Show();
	mpSettingsDialog = NULL;
	if (bOK)
	{
		KeepKeymap();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The commands' keys, as the Keymap page or the component chooser left
// them, bound and written to the user's file, the subcircuits' to the
// project.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::KeepKeymap(void)
{
	KeepSubcircuitKeys();
	mpCommands->BindKeys(mpWindow->GetComponentInput());
	if (mszKeymapFile.Empty())
	{
		gcLogger.Info("Changed the keymap.");
	}
	else if (mpCommands->WriteKeys(mszKeymapFile.Text()))
	{
		gcLogger.Info2("Saved the keymap [", mszKeymapFile.Text(), "].", NULL);
	}
	else
	{
		gcLogger.Warning2(__METHOD__, " Changed the keymap, but it couldn't be saved for next time [", mszKeymapFile.Text(), "].", NULL);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// For checking: what a user would do on Settings' Keymap (szEdits, see
// CKeymapPage::ApplyEdits), then OK, without the dialog being shown.
// False if there's no window input to bind the keys to.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::ApplyKeymapEdits(const char* szEdits)
{
	Ptr<CSettingsDialog>	pDialog;
	Ptr<CKeymapPage>		pPage;

	if (mpWindow->GetComponentInput() == NULL)
	{
		return false;
	}
	pDialog = OTMalloc<CSettingsDialog>(mpWindow, &msDialogLook);
	pPage = CreateKeymapPage(pDialog);
	pDialog->AddPage(pPage);
	pPage->ApplyEdits(szEdits);
	pPage->Keep();
	KeepKeymap();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// For checking: what a user would do with the component chooser's
// shortcut (szEdits, see CLogicimComponentChooser::ApplyEdits), then
// closing it.  False if there are no keyboards to bind keys to.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::ApplyChooserEdits(const char* szEdits)
{
	Ptr<CLogicimComponentChooser>	pChooser;

	if (mpWindow->GetComponentInput() == NULL)
	{
		return false;
	}
	pChooser = OTMalloc<CLogicimComponentChooser>(mpWindow, &msDialogLook, &mpLogicimCircuit, mszChooserSelected.Text(), &mpCommands, mpWindow->GetComponentInput());
	pChooser->ApplyEdits(szEdits);
	if (pChooser->KeysChanged())
	{
		KeepKeymap();
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Window, Reset Window Layout: the tool windows back where they start,
// Simulation in front of Faults.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ResetLayout(void)
{
	Ptr<CDockPane>	pPane;

	mpDock->ResetLayout();
	pPane = mpDock->GetPane(LOGICIM_SIMULATION_PANE);
	pPane->GetGroup()->SelectPane(pPane);
}


//////////////////////////////////////////////////////////////////////////
//
// An item for each recent project, the latest first, numbered as the
// IDE's recent solutions: "1 /home/.../FlipFlop.xml".  With none, one
// that says so.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowRecentMenu(void)
{
	CRecentFiles*	pcRecent;
	Ptr<CMenuItem>	pItem;
	CChars			szText;
	size			i;

	if (mpRecentMenu.IsNull())
	{
		return;
	}
	pcRecent = mcSettings.GetRecent();
	mpRecentMenu->RemoveAllItems();
	if (pcRecent->NumFiles() == 0)
	{
		mpRecentMenu->AddItem("(No recent projects)")->SetEnabled(false);
		return;
	}
	szText.Init();
	for (i = 0; i < pcRecent->NumFiles(); i++)
	{
		szText.Clear();
		szText.Append((uint32)(i + 1));
		szText.Append(' ');
		szText.Append(pcRecent->GetFile(i));
		pItem = mpRecentMenu->AddItem(szText.Text());
		pItem->SetTag((int32)i);
		pItem->GetClickEvent()->Add(this, &CLogicimWindowContent::RecentItemClicked);
	}
	szText.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// A recent project's item: it is loaded at the next tick, once its menu
// is done with the click.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::RecentItemClicked(CMenuItem* pcItem)
{
	muiQueuedRecent = (size)pcItem->GetTag();
	mpWindow->Post(this, &CLogicimWindowContent::OpenQueuedRecentProject);
}


//////////////////////////////////////////////////////////////////////////
//
// File, Exit and the window's close button: true if LogiCim can close
// now.  With changes it asks to save them at the next tick (a dialog
// can't be shown from the input that exits), and closes itself then
// unless asked not to.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::RequestExit(void)
{
	if (!mpLogicimCircuit->IsModified())
	{
		return true;
	}
	mpWindow->Post(this, &CLogicimWindowContent::AskToSaveAndExit);
	return false;
}


void CLogicimWindowContent::AskToSaveAndExit(void)
{
	if (AskToSaveProject())
	{
		mpWindow->Stop();
	}
}


void CLogicimWindowContent::OpenQueuedRecentProject(void)
{
	size	uiIndex;

	uiIndex = muiQueuedRecent;
	muiQueuedRecent = MAX_SIZE;
	if (AskToSaveProject())
	{
		OpenRecentProject(uiIndex);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The recent project uiIndex (0 the latest) is loaded as Load Project
// would.  One that isn't there any more is taken off.  False if it
// couldn't be loaded, or there isn't one.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::OpenRecentProject(size uiIndex)
{
	CFileUtil	cFileUtil;
	CChars		szFilename;
	bool		bResult;

	if (uiIndex >= mcSettings.GetRecent()->NumFiles())
	{
		return false;
	}
	szFilename.Init(mcSettings.GetRecent()->GetFile(uiIndex));
	bResult = LoadProject(szFilename.Text());
	if (!bResult && !cFileUtil.Exists(szFilename.Text()))
	{
		mcSettings.RemoveRecent(szFilename.Text());
		ShowRecentMenu();
		gcLogger.Warning2(__METHOD__, " [", szFilename.Text(), "] isn't there any more.", NULL);
	}
	szFilename.Kill();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// File, Clear Recent Projects: done at the next tick, not while the menu
// that holds Recent Projects is handling the click.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::QueueClearRecentProjects(void)
{
	mpWindow->Post(this, &CLogicimWindowContent::ClearRecentProjects);
}


void CLogicimWindowContent::ClearRecentProjects(void)
{
	mcSettings.ClearRecent();
	ShowRecentMenu();
}


//////////////////////////////////////////////////////////////////////////
//
// How a KiCad import is going, in its dialog: the step last told
// ("Importing Selector 12bit: Placing") above a bar filled as far as the
// boards' steps have been told.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowImportProgress(void)
{
	CChars	szText;
	int64	iDone;
	int64	iTotal;

	mcImportProgress.Get(&szText, &iDone, &iTotal);
	mpImportDialog->SetText(szText.Text());
	mpImportDialog->SetProgress(iDone, iTotal);
	szText.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The import dialog's tick: how the import is going, and once every
// circuit is laid out the dialog is done with.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ImportTick(void)
{
	ShowImportProgress();
	if (mpLogicimCircuit->IsImportKicadSchematicDone())
	{
		mpImportDialog->Finish();
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimImportProgress::Init(void)
{
	mcMutex.Init();
	mszBoard.Init();
	mszStage.Init();
	miBoards = 0;
	miSteps = 0;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimImportProgress::Kill(void)
{
	mszStage.Kill();
	mszBoard.Kill();
	mcMutex.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimImportProgress::Reset(void)
{
	mcMutex.Lock();
	mszBoard.Set("");
	mszStage.Set("");
	miBoards = 0;
	miSteps = 0;
	mcMutex.Unlock();
}


//////////////////////////////////////////////////////////////////////////
//
// A board is counted when it's read, which is its first step.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimImportProgress::Progress(const char* szBoard, const char* szStage, size uiStep, size uiSteps)
{
	mcMutex.Lock();
	mszBoard.Set(szBoard);
	mszStage.Set(szStage);
	miBoards += (uiStep == KICAD_SCHEM_IMPORT_STEP_READ) ? 1 : 0;
	miSteps++;
	mcMutex.Unlock();
}


//////////////////////////////////////////////////////////////////////////
//
// The step last told, as the import's dialog says it, and the steps told of
// all that the boards so far could have (a board whose circuit is placed
// in fewer tries than it might be has fewer, so every step told is short
// of them all until the import is done).
//
//////////////////////////////////////////////////////////////////////////
void CLogicimImportProgress::Get(CChars* pszText, int64* piDone, int64* piTotal)
{
	mcMutex.Lock();
	pszText->Init("Importing ");
	pszText->Append(mszBoard.Text());
	pszText->Append(": ");
	pszText->Append(mszStage.Text());
	*piDone = miSteps;
	*piTotal = miBoards * KICAD_SCHEM_IMPORT_STEPS;
	mcMutex.Unlock();
}


//////////////////////////////////////////////////////////////////////////
//
// Asks for a KiCad schematic and replaces the project with the circuit
// made from it (see ImportKicadSchematic).  Saving the project then writes
// it, and each board drawn on it, to the board's own file.  The imported
// circuit is zoomed to fit.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowImportKicadDialog(void)
{
	const char*				szFilename;

	OTMallocHeld<CFileChooser>(mpFileChooser, mpWindow, &msDialogLook, LOGICIM_IMPORT_TITLE, false, mcSettings.GetKicadImport(), gasKicadFileTypes, sizeof(gasKicadFileTypes) / sizeof(SFileChooserType), mapIcons.Get(LA_LoadProject), mpFileIcon);
	if (mpFileChooser->Show())
	{
		szFilename = mpFileChooser->GetChosen();
		ImportChosenKicadSchematic(szFilename);
	}
	mpFileChooser = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// As Import KiCad Schematic does with the file chosen: it opens on it
// from now on, if it was imported.  Where Load Project opens isn't
// changed.  bCancel is for checking, see ImportKicadSchematic.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::ImportChosenKicadSchematic(const char* szFilename, bool bCancel)
{
	bool	bResult;

	bResult = ImportKicadSchematic(szFilename, bCancel);
	if (bResult)
	{
		mcSettings.SetKicadImport(szFilename);
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// The schematic is imported at the first tick, as LOGICIM_IMPORT asks for
// scripted checks.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::SetStartupImport(const char* szFilename)
{
	mszStartupImport.Set(szFilename);
}


//////////////////////////////////////////////////////////////////////////
//
// Replaces the project with the circuit made from the KiCad schematic, as
// the Import KiCad Schematic dialog does.  Its circuits are laid out on
// other threads: while they are a dialog over the window says how it's
// going, and Cancel there gives the import up with the project as it was.
// With no window shown, as in a scripted check, it just waits for them.
// Call it from a tick, as it shows a dialog.
//
// One converted already, whose LogiCim file is there (see
// GetKicadSchemBoardFile), isn't converted: its file is loaded.
//
// Then the boards drawn on the schematic that the import couldn't make
// whole are told in a dialog, with why (ShowImportFaults), and any of them
// that aren't as KiCad has them now (ShowKicadChanges).
//
// bCancel is for checking: the import is cancelled once it has begun, as
// the dialog's Cancel clicked straight away would, with no dialog shown.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::ImportKicadSchematic(const char* szFilename, bool bCancel)
{
	bool		bResult;
	CFileUtil	cFileUtil;
	CChars		szSchematic;
	CChars		szFile;

	GetFullPath(&szSchematic, szFilename);
	szFile.Init();
	if (GetKicadSchemBoardFile(szSchematic.Text(), &szFile) && cFileUtil.Exists(szFile.Text()) && !bCancel)
	{
		bResult = LoadProject(szFile.Text());
		szFile.Kill();
		szSchematic.Kill();
		return bResult;
	}
	szFile.Kill();
	szSchematic.Kill();

	mcImportProgress.Reset();
	WaitForImport(LOGICIM_IMPORT_TITLE, mpLogicimCircuit->BeginImportKicadSchematic(szFilename, &mcImportProgress), bCancel);
	bResult = mpLogicimCircuit->EndImportKicadSchematic();
	if (bResult)
	{
		gcLogger.Info2("Imported [", szFilename, "].", NULL);
		CloseExtraTabs();
		mcHistory.Clear();
		ZoomToFit(false);
	}
	UpdateInfo();
	if (bResult || !mpWindow->IsShown())
	{
		ShowImportFaults(LOGICIM_IMPORT_TITLE);
	}
	if (bResult)
	{
		ShowKicadChanges();
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Waits for an import that was begun, with its progress dialog if the window
// is shown.  One cancelled there, or with bCancel, is given up.  Its End
// must follow.  False if it was cancelled.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::WaitForImport(const char* szTitle, bool bBegun, bool bCancel)
{
	if (bBegun && mpWindow->IsShown() && !bCancel)
	{
		bCancel = !ShowImportProgressDialog(szTitle);
	}
	if (bCancel)
	{
		mpLogicimCircuit->CancelImportKicadSchematic();
		gcLogger.Info2("Cancelled ", szTitle, ".", NULL);
	}
	return !bCancel;
}


//////////////////////////////////////////////////////////////////////////
//
// The boards that the last import or conversion couldn't make whole, with
// why (CLogicimCircuit::GetImportFaults), in a dialog, or printed with no
// window shown.  Nothing if there are none.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowImportFaults(const char* szTitle)
{
	const char*	szFaults;

	szFaults = mpLogicimCircuit->GetImportFaults();
	if (StrEmpty(szFaults))
	{
		return;
	}
	if (mpWindow->IsShown())
	{
		ShowMessage(szTitle, "These boards drawn on the schematic aren't whole in what was imported:", szFaults);
	}
	else
	{
		printf("Import faults:\n%s", szFaults);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The project's boards that aren't as KiCad has them now, or were converted
// by an older LogiCim (GetKicadSchemChangesText), in a dialog, or printed
// with no window shown.  Nothing if there are none.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowKicadChanges(void)
{
	CChars	szChanges;

	szChanges.Init();
	GetKicadSchemChangesText(mpLogicimCircuit->GetEditor()->GetCircuits(), &szChanges, LOGICIM_IMPORT_FAULTS_SHOWN);
	if (!szChanges.Empty())
	{
		if (mpWindow->IsShown())
		{
			ShowMessage("Boards from KiCad", "These boards were converted from KiCad before this.  File, Convert Again from KiCad converts the board shown again:", szChanges.Text());
		}
		else
		{
			printf("KiCad changes:\n%s", szChanges.Text());
		}
	}
	szChanges.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::CanConvertAgain(void)
{
	return mpLogicimCircuit.IsNotNull() && mpLogicimCircuit->CanConvertAgain();
}


//////////////////////////////////////////////////////////////////////////
//
// Convert Again from KiCad: the board whose circuit is shown, converted from
// its schematic as it is now in place of its circuits here
// (CLogicimCircuit::EndConvertAgain), which undo takes back.  False if it
// couldn't be, which is said, or was cancelled.  Call it from a tick, as it
// shows dialogs.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::ConvertAgain(void)
{
	bool	bResult;
	bool	bCancelled;

	if (!CanConvertAgain())
	{
		return false;
	}
	RecordCircuitNames();
	mcImportProgress.Reset();
	bCancelled = !WaitForImport(LOGICIM_CONVERT_TITLE, mpLogicimCircuit->BeginConvertAgain(&mcImportProgress));
	bResult = mpLogicimCircuit->EndConvertAgain();
	UpdateInfo();
	if (bResult)
	{
		ZoomToFit(false);
		ShowImportFaults(LOGICIM_CONVERT_TITLE);
	}
	else if (!bCancelled && mpWindow->IsShown())
	{
		ShowMessage(LOGICIM_CONVERT_TITLE, "The board couldn't be converted: its KiCad schematic isn't there or couldn't be read.");
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Asks for the folder whose boards are converted again, starting at the
// project's.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowConvertFolderDialog(void)
{
	OTMallocHeld<CFileChooser>(mpFileChooser, mpWindow, &msDialogLook, LOGICIM_CONVERT_FOLDER_TITLE, false, GetProjectDialogStart(true), gasProjectFileTypes, sizeof(gasProjectFileTypes) / sizeof(SFileChooserType), mapIcons.Get(LA_LoadProject), mpFileIcon);
	mpFileChooser->SetChoosesFolder();
	if (mpFileChooser->Show())
	{
		ConvertFolder(mpFileChooser->GetChosen());
	}
	mpFileChooser = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Convert Folder Again from KiCad: every LogiCim file under the folder that
// was converted from KiCad, and hasn't been changed here since, is converted
// again and written (CLogicimCircuit::EndConvertFolder).  What was done is
// told in a dialog, or printed with no window shown.  The project is loaded
// again if it uses any of them; it must have no changes.  False if none was
// converted.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::ConvertFolder(const char* szFolder)
{
	CChars		szText;
	CChars		szProject;
	bool		bResult;
	bool		bProject;
	bool		bCancelled;
	CFileUtil	cFileUtil;

	mcImportProgress.Reset();
	bCancelled = !WaitForImport(LOGICIM_CONVERT_FOLDER_TITLE, mpLogicimCircuit->BeginConvertFolder(szFolder, &mcImportProgress));
	szText.Init();
	bResult = mpLogicimCircuit->EndConvertFolder(&szText, &bProject);
	szProject.Init(mpLogicimCircuit->GetFilename());
	if (bProject && cFileUtil.Exists(szProject.Text()))
	{
		LoadProject(szProject.Text());
	}
	szProject.Kill();
	if (!mpWindow->IsShown())
	{
		printf("%s", szText.Text());
	}
	else if (!bCancelled)
	{
		ShowMessage(LOGICIM_CONVERT_FOLDER_TITLE, "The boards under the folder that were converted from KiCad:", szText.Text());
	}
	szText.Kill();
	if (bResult)
	{
		ShowImportFaults(LOGICIM_CONVERT_FOLDER_TITLE);
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Shows the import's progress dialog over the window until the import
// begun has laid its circuits out.  False if the dialog was cancelled
// first: the import is still going.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::ShowImportProgressDialog(const char* szTitle)
{
	bool	bLaidOut;

	OTMallocHeld<CProgressDialog>(mpImportDialog, mpWindow, &msDialogLook, szTitle, "");
	mpImportDialog->SetTicker(this, &CLogicimWindowContent::ImportTick);
	ShowImportProgress();
	bLaidOut = mpImportDialog->Show();
	mpImportDialog = NULL;
	return bLaidOut;
}
