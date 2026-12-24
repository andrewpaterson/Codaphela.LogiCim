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
#include "BaseLib/PointerFunctions.h"
#include "BaseLib/StringHelper.h"
#include "StandardLib/Objects.h"
#include "StandardLib/ObjectReader.h"
#include "StandardLib/ObjectWriter.h"
#include "WindowLib/ClearCanvasDraw.h"
#include "WindowLib/FillContainer.h"
#include "WindowLib/RoundedBoxCanvasDraw.h"
#include "WindowLib/IconComponent.h"
#include "WindowLib/JewelImageGenerator.h"
#include "LogicimLib/ComponentLibraries.h"
#include "LogicimLib/ComponentPlacement.h"
#include "LogicimLib/CircuitEditor.h"
#include "LogicimCircuit.h"
#include "LogicimWindowContent.h"
#include "LogicimComponentChooser.h"


#define CHOOSER_WIDTH			760
#define CHOOSER_HEIGHT			560
#define CHOOSER_ROW_HEIGHT		22
#define CHOOSER_GAP				8  //Between the filter, the list, the preview and the details.
#define CHOOSER_INDENT			6  //Of a library's chevron.
#define CHOOSER_CHEVRON_WIDTH	18  //The column of the libraries' chevrons, a component's name starts after it.
#define CHOOSER_NAME_WIDTH		170  //Of the column of components' names.


//////////////////////////////////////////////////////////////////////////
//
// Starts with no filter and every library closed, the library of the
// component of that element (or subcircuit) name selected, otherwise the
// first.  The circuit (its editor, colours and fonts), the commands and
// the input must outlive the chooser.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimComponentChooser::Init(Ptr<CWindow> pOwner, SDialogLook* psLook, CLogicimCircuit* pcCircuit, const char* szSelected, CCommandSet* pcCommands, CComponentInput* pcInput)
{
	Ptr<CComponent>		pBody;
	CColourFormatHelper	cFormat;
	int					i;
	int					iLibrary;
	int					iEntry;

	PreInit();

	mpcCircuit = pcCircuit;
	maiExpanded.Init();
	mpcPreview = NULL;
	mszChosen.Init();
	mbChosenSubcircuit = false;
	masRows.Init();
	mapcSubcircuits.Init();
	mpcCommands = pcCommands;
	mcKeys.Init(pcCommands);
	mcGiver.Init(&mcKeys, pcInput);
	mbKeysChanged = false;

	OTMallocHeld<CDialog>(mpDialog, pOwner, psLook, "Choose Component");
	mcGiver.SetDialog(mpDialog->GetWindow(), psLook);
	mpDialog->GetWindow()->GetColourFormat(&cFormat);
	pBody = CreateBody();
	mpDialog->SetBody(pBody, mpFilter);

	FindSubcircuits();
	for (i = 0; i < NumLibraries(); i++)
	{
		maiExpanded.Add(0);
	}
	mpFilter->GetChangeEvent()->Add(this, &CLogicimComponentChooser::FilterChanged);

	iLibrary = -1;
	iEntry = -1;
	FindEntry(szSelected, &iLibrary, &iEntry);
	FillList(iLibrary, -1);

	PostInit();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimComponentChooser::Class(void)
{
	Transient();  //The UI is built by code: never saved.
	M_Pointer(mpDialog);
	U_Pointer(mpcCircuit);
	M_Pointer(mpFilter);
	M_Pointer(mpList);
	M_Pointer(mpPreviewDraw);
	M_Pointer(mpPreview);
	M_Pointer(mpName);
	M_Pointer(mpDescription);
	M_Pointer(mpLibrary);
	M_Pointer(mpShortcut);
	M_Pointer(mpAddShortcut);
	M_Pointer(mpRemoveShortcut);
	M_Pointer(mpShortcutStatus);
	M_Pointer(mpCapture);
	U_Pointer(mpcCommands);
	U_Unknown(CCommandSetKeys, mcKeys);
	U_Unknown(CKeyGiver, mcGiver);
	U_Bool(mbKeysChanged);
	U_Unknown(CArrayInt, maiExpanded);
	U_Unknown(CArrayLogicimChooserRow, masRows);
	U_Unknown(CArrayCircuitViewPtr, mapcSubcircuits);
	U_Pointer(mpcPreview);
	U_String(mszChosen);
	U_Bool(mbChosenSubcircuit);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimComponentChooser::Free(void)
{
	//An object's memory is freed without its destructor running so the chooser takes itself off the widgets still
	//here.  The dialog, the widgets and the preview's draw are freed with the chooser's pointers; the draw only points
	//to the preview.
	if (mpList.IsNotNull())
	{
		mpList->GetSelectionEvent()->Remove(this);
		mpList->GetActivationEvent()->Remove(this);
	}
	if (mpFilter.IsNotNull())
	{
		mpFilter->GetChangeEvent()->Remove(this);
	}
	if (mpAddShortcut.IsNotNull())
	{
		mpAddShortcut->GetClickEvent()->Remove(this);
		mpRemoveShortcut->GetClickEvent()->Remove(this);
	}
	KillPreview();
	mcGiver.Kill();

	mapcSubcircuits.Kill();
	masRows.Kill();
	maiExpanded.Kill();
	mszChosen.Kill();
	mpcCircuit = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The filter on top, the list and the selected component's shortcut and
// preview side by side under it, and the details along the bottom.
//
//////////////////////////////////////////////////////////////////////////
Ptr<CComponent> CLogicimComponentChooser::CreateBody(void)
{
	Ptr<CWindow>			pWindow;
	SDialogLook*			psLook;
	Ptr<CGridContainer>		pBody;
	Ptr<CGridContainer>		pDetails;
	Ptr<CGridContainer>		pPreview;
	Ptr<CScrollPane>		pScrollPane;
	Ptr<CFillContainer>		pGap;
	SInsets					sInsets;
	int						aiInsets[4] = { 0, 6, 0, 6 };

	pWindow = mpDialog->GetWindow();
	psLook = mpDialog->GetLook();
	pBody = OTMalloc<CGridContainer>(pWindow);

	OTMallocHeld<CTextField>(mpFilter, pWindow, psLook->pcTheme, "");
	mpFilter->SetColumns(10);
	mpFilter->SetAlignment(CSH_Stretch, CSV_Center);
	pBody->AddComponent(mpFilter, 0, 0, 3, 1, 1, 0);

	pGap = OTMalloc<CFillContainer>(pWindow);
	pGap->SetDesiredSize(CHOOSER_GAP, CHOOSER_GAP);
	pBody->AddComponent(pGap, 0, 1);

	sInsets.Init(aiInsets);
	OTMallocHeld<CListContainer>(mpList, pWindow, psLook->pcTheme);
	mpList->SetHighlightDraws(OTMalloc<CRoundedBoxCanvasDraw>(psLook->pcTheme->GetColour(TC_ListSelected), 4, &sInsets), OTMalloc<CRoundedBoxCanvasDraw>(psLook->pcTheme->GetColour(TC_ListHover), 4, &sInsets));
	mpList->SetAlignment(CSH_Stretch, CSV_Top);
	mpList->SetDoubleClickActivates(true);  //A click selects; a double click (or enter) opens a library or chooses a component.
	mpList->GetSelectionEvent()->Add(this, &CLogicimComponentChooser::SelectionChanged);
	mpList->GetActivationEvent()->Add(this, &CLogicimComponentChooser::ItemActivated);
	pScrollPane = OTMalloc<CScrollPane>(pWindow, psLook->pcTheme);
	pScrollPane->SetContent(mpList);
	pScrollPane->SetAlignment(CSH_Stretch, CSV_Stretch);
	pBody->AddComponent(pScrollPane, 0, 2, 1, 1, 1, 1);

	pGap = OTMalloc<CFillContainer>(pWindow);
	pGap->SetDesiredSize(CHOOSER_GAP, CHOOSER_GAP);
	pBody->AddComponent(pGap, 1, 2);

	OTMallocHeld<CCircuitCanvasDraw>(mpPreviewDraw, mpcCircuit);
	mpPreviewDraw->SetGrid(false);
	mpPreviewDraw->SetPreviewOnly(true);  //A library's row shows nothing, not the project's circuit.
	OTMallocHeld<CCanvas>(mpPreview, pWindow, mpPreviewDraw);
	mpPreview->SetAlignment(CSH_Stretch, CSV_Stretch);
	pPreview = OTMalloc<CGridContainer>(pWindow);
	pPreview->SetAlignment(CSH_Stretch, CSV_Stretch);
	pPreview->AddComponent(CreateShortcut(), 0, 0, 1, 1, 1, 0);
	pPreview->AddComponent(mpPreview, 0, 1, 1, 1, 1, 1);
	pBody->AddComponent(pPreview, 2, 2, 1, 1, 1, 1);

	pGap = OTMalloc<CFillContainer>(pWindow);
	pGap->SetDesiredSize(CHOOSER_GAP, CHOOSER_GAP);
	pBody->AddComponent(pGap, 0, 3);

	pDetails = OTMalloc<CGridContainer>(pWindow);
	pDetails->SetAlignment(CSH_Stretch, CSV_Top);
	OTMallocHeld<CLabel>(mpName, pWindow, psLook->pcTheme->GetFont(), " ");
	mpName->SetAlignment(CSH_Left, CSV_Center);
	OTMallocHeld<CLabel>(mpDescription, pWindow, psLook->pcDimFont, " ");
	mpDescription->SetAlignment(CSH_Left, CSV_Center);
	OTMallocHeld<CLabel>(mpLibrary, pWindow, psLook->pcDimFont, " ");
	mpLibrary->SetAlignment(CSH_Left, CSV_Center);
	pDetails->AddComponent(mpName, 0, 0, 1, 1, 1, 0);
	pDetails->AddComponent(mpDescription, 0, 1, 1, 1, 1, 0);
	pDetails->AddComponent(mpLibrary, 0, 2, 1, 1, 1, 0);
	pBody->AddComponent(pDetails, 0, 4, 3, 1, 1, 0);
	return pBody;
}


//////////////////////////////////////////////////////////////////////////
//
// The project's circuits that can go in the circuit being edited: not
// itself, not one that holds it, and of another file's only its main
// circuit.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimComponentChooser::FindSubcircuits(void)
{
	CCircuitEditor*		pcEditor;
	CCircuitViews*		pcCircuits;
	CCircuitView*		pcSubcircuit;
	size				i;

	pcEditor = mpcCircuit->GetEditor();
	pcCircuits = pcEditor->GetCircuits();
	for (i = 0; i < pcCircuits->NumCircuits(); i++)
	{
		pcSubcircuit = pcCircuits->Get(i);
		if (pcCircuits->CanPlace(pcSubcircuit, pcEditor->GetCircuit()))
		{
			mapcSubcircuits.Add(pcSubcircuit);
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The libraries, and the subcircuits as the last.
//
//////////////////////////////////////////////////////////////////////////
int CLogicimComponentChooser::NumLibraries(void) const
{
	return (int)NumComponentLibraries() + 1;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
int CLogicimComponentChooser::NumEntries(int iLibrary)
{
	if (iLibrary == (int)NumComponentLibraries())
	{
		return (int)mapcSubcircuits.NumElements();
	}
	return (int)GetComponentLibrary(iLibrary)->uiNumEntries;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CLogicimComponentChooser::GetLibraryName(int iLibrary)
{
	if (iLibrary == (int)NumComponentLibraries())
	{
		return "Subcircuits";
	}
	return GetComponentLibrary(iLibrary)->szName;
}


//////////////////////////////////////////////////////////////////////////
//
// The name the component is shown by.
//
//////////////////////////////////////////////////////////////////////////
const char* CLogicimComponentChooser::GetEntryName(int iLibrary, int iEntry)
{
	if (iLibrary == (int)NumComponentLibraries())
	{
		return mapcSubcircuits.GetPtr(iEntry)->GetTypeName();
	}
	return GetComponentLibrary(iLibrary)->asEntries[iEntry].szName;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CLogicimComponentChooser::GetEntryDescription(int iLibrary, int iEntry)
{
	if (iLibrary == (int)NumComponentLibraries())
	{
		return mapcSubcircuits.GetPtr(iEntry)->GetFile()->IsOwn() ? "An instance of the project's subcircuit." : "An instance of the subcircuit in a file the project includes.";
	}
	return GetComponentLibrary(iLibrary)->asEntries[iEntry].szDescription;
}


//////////////////////////////////////////////////////////////////////////
//
// Whether the filter matches the component (see ComponentMatchesFilter).
// A subcircuit is matched on its name and its library's.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimComponentChooser::EntryMatches(int iLibrary, int iEntry)
{
	SComponentLibrary*	psLibrary;
	const char*			szFilter;

	szFilter = mpFilter->GetText();
	if (iLibrary == (int)NumComponentLibraries())
	{
		return TextMatchesFilter(mapcSubcircuits.GetPtr(iEntry)->GetTypeName(), szFilter) || TextMatchesFilter("Subcircuits", szFilter);
	}
	psLibrary = GetComponentLibrary(iLibrary);
	return ComponentMatchesFilter(psLibrary, &psLibrary->asEntries[iEntry], szFilter);
}


//////////////////////////////////////////////////////////////////////////
//
// The library and entry of the component of the element (or subcircuit)
// name.  False if there's none.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimComponentChooser::FindEntry(const char* szName, int* piLibrary, int* piEntry)
{
	int		i;
	int		j;

	for (i = 0; i < NumLibraries(); i++)
	{
		for (j = 0; j < NumEntries(i); j++)
		{
			if (((i == (int)NumComponentLibraries()) ? StringCompare(mapcSubcircuits.GetPtr(j)->GetKey(), szName) : StringCompare(GetComponentLibrary(i)->asEntries[j].szXMLName, szName)) == 0)
			{
				*piLibrary = i;
				*piEntry = j;
				return true;
			}
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// With a filter, every library with a component it matches is opened and
// the others closed, as KiCad's are.  Without one they're all closed.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimComponentChooser::ExpandMatching(void)
{
	int		i;
	int		j;
	bool	bFiltered;
	int		iExpanded;

	bFiltered = !StrEmpty(mpFilter->GetText());
	for (i = 0; i < NumLibraries(); i++)
	{
		iExpanded = 0;
		if (bFiltered)
		{
			for (j = 0; j < NumEntries(i); j++)
			{
				if (EntryMatches(i, j))
				{
					iExpanded = 1;
					break;
				}
			}
		}
		maiExpanded.SetValue(i, iExpanded);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A row for each library with a component the filter matches and, under
// each open library, a row for each of those components.  The row of the
// library and entry given is selected (iSelectEntry is -1 for a library's
// row) if it's shown, otherwise the first.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimComponentChooser::FillList(int iSelectLibrary, int iSelectEntry)
{
	int		i;
	int		j;
	int		iMatches;
	int32	iSelect;

	//The chooser doesn't hear the rows it takes away and puts back, only the row it selects after.
	mpList->GetSelectionEvent()->Remove(this);
	mpList->RemoveAllComponents();
	masRows.ReInit();

	iSelect = -1;
	for (i = 0; i < NumLibraries(); i++)
	{
		iMatches = 0;
		for (j = 0; j < NumEntries(i); j++)
		{
			if (EntryMatches(i, j))
			{
				iMatches++;
			}
		}
		if (iMatches == 0)
		{
			continue;
		}

		if ((i == iSelectLibrary) && (iSelectEntry == -1))
		{
			iSelect = mpList->NumRows();
		}
		AddLibraryRow(i);
		if (maiExpanded.GetValue(i))
		{
			for (j = 0; j < NumEntries(i); j++)
			{
				if (EntryMatches(i, j))
				{
					if ((i == iSelectLibrary) && (j == iSelectEntry))
					{
						iSelect = mpList->NumRows();
					}
					AddComponentRow(i, j);
				}
			}
		}
	}
	if ((iSelect == -1) && (mpList->NumRows() > 0))
	{
		iSelect = 0;
	}

	mpList->GetSelectionEvent()->Add(this, &CLogicimComponentChooser::SelectionChanged);
	mpList->Select(iSelect);
	ShowComponent(iSelect);
}


//////////////////////////////////////////////////////////////////////////
//
// A chevron, pointing down if the library's open, and its name.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimComponentChooser::AddLibraryRow(int iLibrary)
{
	Ptr<CWindow>			pWindow;
	Ptr<CFillContainer>		pGap;
	Ptr<CIconComponent>		pChevron;
	Ptr<CLabel>				pLabel;
	int32					iRow;
	SLogicimChooserRow*		psRow;

	pWindow = mpDialog->GetWindow();
	iRow = mpList->AddRow(true);
	pGap = OTMalloc<CFillContainer>(pWindow);
	pGap->SetDesiredSize(CHOOSER_INDENT, CHOOSER_ROW_HEIGHT);
	pChevron = OTMalloc<CIconComponent>(pWindow, mpDialog->GetLook()->pcTheme->GetImage(maiExpanded.GetValue(iLibrary) ? TI_DownChevron : TI_Chevron), CHOOSER_CHEVRON_WIDTH, CHOOSER_ROW_HEIGHT);
	pChevron->SetCelAlignment(CSH_Left, CSV_Center);
	pLabel = OTMalloc<CLabel>(pWindow, mpDialog->GetLook()->pcTheme->GetFont(), GetLibraryName(iLibrary));
	pLabel->SetAlignment(CSH_Left, CSV_Center);
	mpList->AddToRow(iRow, pGap, 0);
	mpList->AddToRow(iRow, pChevron, 1);
	mpList->AddToRow(iRow, pLabel, 2, 2, 1);
	psRow = masRows.Add();
	psRow->iLibrary = iLibrary;
	psRow->iEntry = -1;
}


//////////////////////////////////////////////////////////////////////////
//
// The component's name under its library's name, then its description,
// dimmed.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimComponentChooser::AddComponentRow(int iLibrary, int iEntry)
{
	Ptr<CWindow>			pWindow;
	Ptr<CFillContainer>		pGap;
	Ptr<CLabel>				pName;
	Ptr<CLabel>				pDescription;
	int32					iRow;
	SLogicimChooserRow*		psRow;

	pWindow = mpDialog->GetWindow();
	iRow = mpList->AddRow(true);
	pGap = OTMalloc<CFillContainer>(pWindow);
	pGap->SetDesiredSize(CHOOSER_INDENT, CHOOSER_ROW_HEIGHT);
	pName = OTMalloc<CLabel>(pWindow, mpDialog->GetLook()->pcTheme->GetFont(), GetEntryName(iLibrary, iEntry));
	pName->SetDesiredSize(CHOOSER_NAME_WIDTH, -1);
	pName->SetAlignment(CSH_Left, CSV_Center);
	pDescription = OTMalloc<CLabel>(pWindow, mpDialog->GetLook()->pcDimFont, GetEntryDescription(iLibrary, iEntry));
	pDescription->SetAlignment(CSH_Left, CSV_Center);
	mpList->AddToRow(iRow, pGap, 0, 2);
	mpList->AddToRow(iRow, pName, 2);
	mpList->AddToRow(iRow, pDescription, 3, 1, 1);
	psRow = masRows.Add();
	psRow->iLibrary = iLibrary;
	psRow->iEntry = iEntry;
}


//////////////////////////////////////////////////////////////////////////
//
// The element name of the row's component or its subcircuit's key; NULL
// for a library's row.
//
//////////////////////////////////////////////////////////////////////////
const char* CLogicimComponentChooser::GetRowName(int32 iRow)
{
	SLogicimChooserRow*		psRow;

	psRow = GetRow(iRow);
	if ((psRow == NULL) || (psRow->iEntry == -1))
	{
		return NULL;
	}
	if (psRow->iLibrary == (int)NumComponentLibraries())
	{
		return mapcSubcircuits.GetPtr(psRow->iEntry)->GetKey();
	}
	return GetComponentLibrary(psRow->iLibrary)->asEntries[psRow->iEntry].szXMLName;
}


//////////////////////////////////////////////////////////////////////////
//
// The list's row iRow, NULL if there's no such row (-1 for none).
//
//////////////////////////////////////////////////////////////////////////
SLogicimChooserRow* CLogicimComponentChooser::GetRow(int32 iRow)
{
	if ((iRow < 0) || ((size)iRow >= masRows.NumElements()))
	{
		return NULL;
	}
	return masRows.Get(iRow);
}


//////////////////////////////////////////////////////////////////////////
//
// Previews the row's component, as it would be placed, and shows its
// details.  Nothing for a library's row or no row.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimComponentChooser::ShowComponent(int32 iRow)
{
	CCircuitEditor*			pcEditor;
	const char*				szName;
	int						iLibrary;
	SComponentLibrary*		psLibrary;
	SComponentLibraryEntry*	psEntry;
	CChars					sz;
	SLogicimChooserRow*		psRow;

	mpPreviewDraw->SetPreview(NULL);
	mpPreview->Invalidate();
	KillPreview();
	ShowShortcut();

	psRow = GetRow(iRow);
	szName = GetRowName(iRow);
	if (szName == NULL)
	{
		mpName->SetText(" ");
		mpDescription->SetText(" ");
		mpLibrary->SetText(" ");
		return;
	}

	pcEditor = mpcCircuit->GetEditor();
	sz.Init();
	iLibrary = psRow->iLibrary;
	if (iLibrary == (int)NumComponentLibraries())
	{
		mpcPreview = NewPlacedSubcircuitInstanceView(pcEditor->GetCircuits()->Get(szName), 0, 0, ROT_East, mpcCircuit->GetFonts());
		mpName->SetText(GetEntryName(iLibrary, psRow->iEntry));
		mpDescription->SetText(GetEntryDescription(iLibrary, psRow->iEntry));
		sz.Append("Library: Subcircuits");
		if (!mapcSubcircuits.GetPtr(psRow->iEntry)->GetFile()->IsOwn())
		{
			sz.Append("    File: ");
			sz.Append(mapcSubcircuits.GetPtr(psRow->iEntry)->GetFile()->szPath);
		}
	}
	else
	{
		psLibrary = GetComponentLibrary(iLibrary);
		psEntry = &psLibrary->asEntries[psRow->iEntry];
		mpcPreview = NewPlacedComponentView(szName, 0, 0, ROT_East, pcEditor->GetCircuit(), mpcCircuit->GetFonts());
		mpName->SetText(psEntry->szName);
		mpDescription->SetText(psEntry->szDescription);
		sz.Append("Library: ");
		sz.Append(psLibrary->szName);
		sz.Append("    Keywords: ");
		sz.Append(psEntry->szKeywords);
	}
	mpLibrary->SetText(sz.Text());
	sz.Kill();
	mpPreviewDraw->SetPreview(mpcPreview);
	mpPreview->Invalidate();
}


//////////////////////////////////////////////////////////////////////////
//
// "Shortcut: Shift+A (Circuit)", Add Shortcut and Remove under it, and
// under them what the last change did.
//
//////////////////////////////////////////////////////////////////////////
Ptr<CComponent> CLogicimComponentChooser::CreateShortcut(void)
{
	Ptr<CWindow>		pWindow;
	SDialogLook*		psLook;
	Ptr<CGridContainer>	pShortcut;
	Ptr<CFillContainer>	pGap;

	pWindow = mpDialog->GetWindow();
	psLook = mpDialog->GetLook();
	pShortcut = OTMalloc<CGridContainer>(pWindow);
	pShortcut->SetAlignment(CSH_Stretch, CSV_Top);
	OTMallocHeld<CLabel>(mpShortcut, pWindow, psLook->pcTheme->GetFont(), " ");
	mpShortcut->SetAlignment(CSH_Left, CSV_Center);
	pShortcut->AddComponent(mpShortcut, 0, 0, 4, 1, 1, 0);
	OTMallocHeld<CButton>(mpAddShortcut, pWindow, psLook->pcTheme, "Add Shortcut...");
	mpAddShortcut->SetAlignment(CSH_Left, CSV_Center);
	mpAddShortcut->GetClickEvent()->Add(this, &CLogicimComponentChooser::AddShortcutClicked);
	pShortcut->AddComponent(mpAddShortcut, 0, 1);
	pGap = OTMalloc<CFillContainer>(pWindow);
	pGap->SetDesiredSize(CHOOSER_GAP, 1);
	pShortcut->AddComponent(pGap, 1, 1);
	OTMallocHeld<CButton>(mpRemoveShortcut, pWindow, psLook->pcTheme, "Remove");
	mpRemoveShortcut->SetAlignment(CSH_Left, CSV_Center);
	mpRemoveShortcut->GetClickEvent()->Add(this, &CLogicimComponentChooser::RemoveShortcutClicked);
	pShortcut->AddComponent(mpRemoveShortcut, 2, 1);
	pGap = OTMalloc<CFillContainer>(pWindow);
	pShortcut->AddComponent(pGap, 3, 1, 1, 1, 1, 0);
	OTMallocHeld<CLabel>(mpShortcutStatus, pWindow, psLook->pcDimFont, " ");
	mpShortcutStatus->SetAlignment(CSH_Left, CSV_Center);
	pShortcut->AddComponent(mpShortcutStatus, 0, 2, 4, 1, 1, 0);
	pGap = OTMalloc<CFillContainer>(pWindow);
	pGap->SetDesiredSize(1, CHOOSER_GAP);
	pShortcut->AddComponent(pGap, 0, 3);
	return pShortcut;
}


//////////////////////////////////////////////////////////////////////////
//
// The command that places the row's component or subcircuit, NULL for a
// library's row and for an included file's subcircuit, which has none.
//
//////////////////////////////////////////////////////////////////////////
CCommand* CLogicimComponentChooser::GetRowCommand(int32 iRow)
{
	SLogicimChooserRow*	psRow;
	Ptr<CCommand>		pCommand;

	psRow = GetRow(iRow);
	if ((psRow == NULL) || (psRow->iEntry < 0))
	{
		return NULL;
	}
	pCommand = FindLogicimPlaceCommand(mpcCommands, GetRowName(iRow), psRow->iLibrary == (int)NumComponentLibraries());
	return &pCommand;
}


//////////////////////////////////////////////////////////////////////////
//
// The selected component's keys; none for a row that has no command.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimComponentChooser::ShowShortcut(void)
{
	CCommand*	pcCommand;
	CChars		sz;

	pcCommand = GetRowCommand(mpList->GetSelected());
	sz.Init("Shortcut: ");
	if (pcCommand == NULL)
	{
		sz.Set(" ");
	}
	else if (pcCommand->NumKeys() == 0)
	{
		sz.Append("none");
	}
	else
	{
		AppendKeyListText(&sz, pcCommand->GetKeyList());
	}
	mpShortcut->SetText(sz.Text());
	sz.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Add Shortcut for the selected component, from the dialog's tick: a
// dialog can't be shown from a button's input action.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimComponentChooser::AddShortcutClicked(CButton* pcButton) { mpDialog->GetWindow()->Post(this, &CLogicimComponentChooser::ShowCapture); }
void CLogicimComponentChooser::RemoveShortcutClicked(CButton* pcButton) { RemoveShortcut(); }


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimComponentChooser::ShowCapture(void)
{
	CCommand*	pcCommand;
	CChars		szKeys;

	pcCommand = GetRowCommand(mpList->GetSelected());
	if (pcCommand == NULL)
	{
		mpShortcutStatus->SetText("Select a component first.");
		return;
	}
	OTMallocHeld<CKeyCaptureDialog>(mpCapture, mpDialog->GetWindow(), mpDialog->GetLook(), this, pcCommand, pcCommand->GetFirstContext());
	if (mpCapture->Show())
	{
		szKeys.Init(mpCapture->GetKeys());
		AddShortcut(szKeys.Text(), mpCapture->GetContext());
		szKeys.Kill();
	}
	mpCapture = NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Add Shortcut's keys for the selected component.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimComponentChooser::DescribeCapturedKeys(const char* szContext, const char* szKeys, CChars* pszMessage)
{
	CCommand*	pcCommand;

	pcCommand = GetRowCommand(mpList->GetSelected());
	if (pcCommand == NULL)
	{
		return false;
	}
	return mcGiver.Describe(mcKeys.Find(pcCommand), szContext, szKeys, pszMessage);
}


//////////////////////////////////////////////////////////////////////////
//
// szKeys go to the selected component's command in szContext (NULL for
// its first), from whichever had them there, asking first.  False, with
// why under the shortcut, if it can't have them or moving them was
// cancelled.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimComponentChooser::AddShortcut(const char* szKeys, const char* szContext)
{
	CCommand*	pcCommand;
	CChars		szMessage;
	bool		bResult;

	pcCommand = GetRowCommand(mpList->GetSelected());
	if (pcCommand == NULL)
	{
		return false;
	}
	szMessage.Init();
	bResult = mcGiver.Give(mcKeys.Find(pcCommand), StrEmpty(szContext) ? pcCommand->GetFirstContext() : szContext, szKeys, &szMessage);
	mpShortcutStatus->SetText(szMessage.Text());
	szMessage.Kill();
	mbKeysChanged |= bResult;
	ShowShortcut();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// The selected component's command has no keys.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimComponentChooser::RemoveShortcut(void)
{
	CCommand*	pcCommand;

	pcCommand = GetRowCommand(mpList->GetSelected());
	if ((pcCommand != NULL) && (pcCommand->NumKeys() > 0))
	{
		pcCommand->GetKeyList()->Clear();
		mbKeysChanged = true;
		mpShortcutStatus->SetText(" ");
		ShowShortcut();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Whether a shortcut was added or removed: the commands have them, but
// they're neither bound nor kept.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimComponentChooser::KeysChanged(void) { return mbKeysChanged; }


//////////////////////////////////////////////////////////////////////////
//
// For checking, what a user would do, separated by semicolons:
// select:<XML name> selects that component (opening its library),
// add:<keys> or add:<context>:<keys> does Add Shortcut with them, remove
// does Remove, and show prints the shortcut line and what the last change
// did.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimComponentChooser::ApplyEdits(const char* szEdits)
{
	CArrayChars	aszEdits;
	size		i;
	char*		sz;
	char*		szColon;
	CChars		szContext;
	int			iLibrary;
	int			iEntry;

	aszEdits.Init();
	aszEdits.Split(szEdits, ';');
	mcGiver.SetAnswer(KGA_Give);
	for (i = 0; i < aszEdits.NumElements(); i++)
	{
		sz = aszEdits.GetText(i);
		if (strncmp(sz, "select:", 7) == 0)
		{
			if (FindEntry(&sz[7], &iLibrary, &iEntry))
			{
				maiExpanded.SetValue(iLibrary, 1);
				FillList(iLibrary, iEntry);
			}
		}
		else if (strncmp(sz, "add:", 4) == 0)
		{
			szColon = strchr(&sz[4], ':');
			szContext.Init();
			if (szColon != NULL)
			{
				szContext.Append(&sz[4], szColon - &sz[4]);
			}
			AddShortcut((szColon != NULL) ? &szColon[1] : &sz[4], szContext.Empty() ? NULL : szContext.Text());
			szContext.Kill();
			printf("Chooser: %s\n", mpShortcutStatus->GetText());
		}
		else if (StringCompare(sz, "remove") == 0)
		{
			RemoveShortcut();
		}
		else if (StringCompare(sz, "show") == 0)
		{
			printf("Chooser: %s %s\n", GetRowName(mpList->GetSelected()), mpShortcut->GetText());
		}
		fflush(stdout);
	}
	mcGiver.SetAnswer(KGA_Ask);
	aszEdits.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimComponentChooser::KillPreview(void)
{
	SafeKill(mpcPreview);
}


//////////////////////////////////////////////////////////////////////////
//
// Returns true if a component was chosen.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimComponentChooser::Show(void)
{
	const char*	szName;
	int32		iRow;

	if (!mpDialog->Show(CHOOSER_WIDTH, CHOOSER_HEIGHT))
	{
		return false;
	}
	iRow = mpList->GetSelected();
	szName = GetRowName(iRow);
	if (szName == NULL)
	{
		return false;
	}
	mszChosen.Set(szName);
	mbChosenSubcircuit = GetRow(iRow)->iLibrary == (int)NumComponentLibraries();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The element name of the component chosen, or the subcircuit's key if
// pbSubcircuit is set.
//
//////////////////////////////////////////////////////////////////////////
char* CLogicimComponentChooser::GetChosen(bool* pbSubcircuit)
{
	*pbSubcircuit = mbChosenSubcircuit;
	return mszChosen.Text();
}


//////////////////////////////////////////////////////////////////////////
//
// The libraries the filter matches are opened, or all closed without a
// filter but for the selected component's.  The selected row stays
// selected if it's still shown.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimComponentChooser::FilterChanged(void)
{
	SLogicimChooserRow*		psRow;
	int						iLibrary;
	int						iEntry;

	iLibrary = -1;
	iEntry = -1;
	psRow = GetRow(mpList->GetSelected());
	if (psRow != NULL)
	{
		iLibrary = psRow->iLibrary;
		iEntry = psRow->iEntry;
	}

	ExpandMatching();
	if (StrEmpty(mpFilter->GetText()) && (iEntry != -1))
	{
		maiExpanded.SetValue(iLibrary, 1);
	}
	FillList(iLibrary, iEntry);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimComponentChooser::SelectionChanged(void)
{
	ShowComponent(mpList->GetSelected());
}


//////////////////////////////////////////////////////////////////////////
//
// A double click, or enter, on a component chooses it; on a library it
// opens or closes it.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimComponentChooser::ItemActivated(void)
{
	SLogicimChooserRow*		psRow;
	int						iLibrary;

	psRow = GetRow(mpList->GetSelected());
	if (psRow == NULL)
	{
		return;
	}
	if (psRow->iEntry != -1)
	{
		mpDialog->Close("OK");
		return;
	}
	iLibrary = psRow->iLibrary;
	maiExpanded.SetValue(iLibrary, maiExpanded.GetValue(iLibrary) ? 0 : 1);
	FillList(iLibrary, -1);
}

