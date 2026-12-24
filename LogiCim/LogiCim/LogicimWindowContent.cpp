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
#include <string.h>
#include "BaseLib/Logger.h"
#include "BaseLib/FileUtil.h"
#include "StandardLib/Objects.h"
#include "StandardLib/ObjectReader.h"
#include "StandardLib/ObjectWriter.h"
#include "SupportLib/ColourARGB32.h"
#include "SupportLib/ImageColour.h"
#include "SupportLib/ImageColourConverter.h"
#include "SupportLib/ImageReader.h"
#include "SupportLib/TrueTypeFont.h"
#include "SupportLib/TrueTypeFontFactory.h"
#include "WindowLib/JewelTheme.h"
#include "WindowLib/ClearCanvasDraw.h"
#include "WindowLib/FillContainer.h"
#include "WindowLib/RoundedBoxCanvasDraw.h"
#include "WindowLib/ToolTips.h"
#include "LogicimComponentChooser.h"
#include "LogicimLib/ComponentLibraries.h"
#include "WindowLib/FileChooser.h"
#include "LogicimLib/ComponentProperties.h"
#include "MicroprocessorLib/LongTime.h"
#include "WindowLib/Clipboard.h"
#include "LogicimLib/CircuitTestFiles.h"
#include "LogicimTestPane.h"
#include "LogicimWindowContent.h"
#include "LogicimWindowContentInternal.h"


//IntelliJ IDEA's new UI dark theme.  The dim text is LogiCim's own, for the status bar and dividers.
#define LOGICIM_DIM_TEXT			Set32BitColour((uint8)0x9D, (uint8)0xA0, (uint8)0xA8)
#define LOGICIM_DEFAULT_SPEED	0.25  //Simulated nanoseconds per millisecond.
#define LOGICIM_SIMULATION_TICK_MILLISECONDS	16  //How often a running simulation is stepped.


//In ELogicimAction's order.  Undo, Redo and Delete are the circuit canvas's keys' commands too, so they show them.
SLogicimActionDesc gasLogicimActions[NUM_LOGICIM_ACTIONS] =
{
	{ "File.NewProject", "New Project", NULL, CIC_Ignored, "new_generic", LDG_NewProject, NULL },
	{ "File.LoadProject", "Load Project", NULL, CIC_Ignored, "directory_open", LDG_LoadProject, NULL },
	{ "File.SaveProject", "Save Project", NULL, CIC_Ignored, "save", LDG_SaveProject, NULL },
	{ "Simulation.New", "New Simulation...", NULL, CIC_Ignored, "new_simulation", LDG_NewSimulation, NULL },
	{ "Simulation.Reset", "Reset Simulation", NULL, CIC_Ignored, "sim_reset", LDG_None, NULL },
	{ "Simulation.Run", "Run Simulation", NULL, CIC_Ignored, "sim_run", LDG_None, NULL },
	{ "Simulation.Pause", "Pause Simulation", NULL, CIC_Ignored, "sim_stop", LDG_None, NULL },
	{ "Simulation.DefaultSpeed", "Default Speed", NULL, CIC_Ignored, "sim_default", LDG_None, NULL },
	{ "Simulation.IncreaseSpeed", "Increase Speed", NULL, CIC_Ignored, "sim_faster", LDG_None, NULL },
	{ "Simulation.DecreaseSpeed", "Decrease Speed", NULL, CIC_Ignored, "sim_slower", LDG_None, NULL },
	{ "Edit.RotateLeft", "Rotate Left", NULL, CIC_Ignored, "rotate_ccw", LDG_None, NULL },
	{ "Edit.RotateRight", "Rotate Right", NULL, CIC_Ignored, "rotate_cw", LDG_None, NULL },
	{ "Edit.FlipHorizontally", "Flip Horizontally", "Control+Shift+F, H", CIC_Ignored, "mirror_h", LDG_None, NULL },
	{ "Edit.FlipVertically", "Flip Vertically", "Control+Shift+F, V", CIC_Ignored, "mirror_v", LDG_None, NULL },
	{ "View.TogglePointView", "Toggle Point View", NULL, CIC_Ignored, "grid", LDG_None, NULL },
	{ "View.ZoomIn", "Zoom In", NULL, CIC_Ignored, "zoom_in", LDG_None, NULL },
	{ "View.ZoomOut", "Zoom Out", NULL, CIC_Ignored, "zoom_out", LDG_None, NULL },
	{ "View.ResetZoom", "Reset Zoom", NULL, CIC_Ignored, "zoom_center_on_screen", LDG_None, NULL },
	{ "View.SelectZoom", "Select Zoom...", NULL, CIC_Ignored, NULL, LDG_SelectZoom, NULL },
	{ "View.ZoomToFitAll", "Zoom to Fit All", NULL, CIC_Ignored, "zoom_fit_in_page", LDG_None, NULL },
	{ "View.ZoomToFitSelection", "Zoom to Fit Selection", NULL, CIC_Ignored, "zoom_selection", LDG_None, NULL },
	{ "View.SimulationTree", "Simulation Tree", NULL, CIC_Ignored, "simulation_tree", LDG_None, NULL },
	{ "Place.Component", "Add Component...", NULL, CIC_Ignored, "add_component", LDG_ChooseComponent, NULL },
	{ "Place.Trace", "Add Trace", NULL, CIC_Ignored, "add_line", LDG_None, NULL },
	{ "Place.Splitter", "Add Splitter", NULL, CIC_Ignored, "add_line2bus", LDG_None, "Splitter" },
	{ "Place.Tunnel", "Add Tunnel", NULL, CIC_Ignored, "add_glabel", LDG_None, "Tunnel" },
	{ "Place.Connection", "Add Connection", NULL, CIC_Ignored, "add_junction", LDG_None, NULL },
	{ "Place.Power", "Add Power", NULL, CIC_Ignored, "add_power", LDG_None, "PositivePower" },
	{ "Place.Label", "Add Label", NULL, CIC_Ignored, "add_label", LDG_None, "Label" },
	{ "Place.Subcircuit", "Add Subcircuit", NULL, CIC_Ignored, "module", LDG_None, NULL },
	{ "Place.NewSubcircuit", "New Subcircuit...", NULL, CIC_Ignored, "new_footprint", LDG_NewSubcircuit, NULL },
	{ "Place.SubcircuitFromFile", "Add Subcircuit from File...", NULL, CIC_Ignored, NULL, LDG_AddSubcircuitFromFile, NULL },
	{ "Edit.Properties", "Properties...", NULL, CIC_Ignored, "edit", LDG_Properties, NULL },
	{ "Edit.Undo", "Undo", NULL, CIC_Undo, "undo", LDG_None, NULL },
	{ "Edit.Redo", "Redo", NULL, CIC_Redo, "redo", LDG_None, NULL },
	{ "Edit.Cut", "Cut", NULL, CIC_Cut, "cut", LDG_None, NULL },
	{ "Edit.Copy", "Copy", NULL, CIC_Copy, "copy", LDG_None, NULL },
	{ "Edit.Paste", "Paste", NULL, CIC_Paste, NULL, LDG_None, NULL },
	{ "Edit.Duplicate", "Duplicate", NULL, CIC_Duplicate, "duplicate", LDG_None, NULL },
	{ "Edit.Delete", "Delete", NULL, CIC_Delete, "trash", LDG_None, NULL },
	{ "File.ImportKicadSchematic", "Import KiCad Schematic...", NULL, CIC_Ignored, "import", LDG_ImportKicadSchematic, NULL },
	{ "File.ConvertAgain", "Convert Again from KiCad", NULL, CIC_Ignored, NULL, LDG_ConvertAgain, NULL },
	{ "File.ConvertFolderAgain", "Convert Folder Again from KiCad...", NULL, CIC_Ignored, NULL, LDG_ConvertFolder, NULL },
	{ "File.Exit", "Exit", NULL, CIC_Ignored, "exit", LDG_None, NULL },
};


//The keys over the circuit, as Logicim's KeyInputsFactory's: bare letters, and shifted ones, that type anywhere else.
struct SLogicimCircuitKeys
{
	const char*	szCommand;
	const char*	szKeys;
};


static SLogicimCircuitKeys gasLogicimCircuitKeys[] =
{
	{ "Edit.RotateLeft", "R" },
	{ "Edit.RotateRight", "Shift+R" },
	{ "Edit.FlipHorizontally", "X" },
	{ "Edit.FlipVertically", "Y" },
	{ "Edit.Properties", "E" },
	{ "Edit.Properties", "Shift+E" },
	{ "Edit.Move", "M" },
	{ "Place.Ground", "G" },
	{ "Place.Power", "V" },
	{ "Place.Pin", "P" },
	{ "Place.Constant", "C" },
	{ "Place.AndGate", "Shift+A" },
	{ "Place.OrGate", "Shift+O" },
	{ "Place.XorGate", "Shift+X" },
	{ "Place.Inverter", "Shift+N" },
	{ "Place.Clock", "Shift+C" },
	{ "Place.Probe", "Shift+P" },
	{ "Place.Splitter", "Shift+S" },
	{ "Place.Tunnel", "Shift+T" },
	{ "Place.Label", "Shift+L" },
	{ "Place.DTypeFlipFlop", "Shift+F" },
};


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::Init(void)
{
	PreInit();

	mpsData = NULL;
	miSimulationCount = 0;
	muiQueuedRecent = MAX_SIZE;
	mbRunning = true;
	mbRanLastTick = false;
	mfNanosecondsPerMillisecond = LOGICIM_DEFAULT_SPEED;
	mapIcons.Init();
	mszSubcircuitShape.Init();
	maszSimulationPaths.Init();
	mszSimulationShape.Init();
	mszSimulationName.Init();
	mcHistory.Init();
	mbNavigating = false;
	maTabPanes.Init();
	maTabCanvases.Init();
	muiActiveTab = 0;
	muiTabsMade = 1;
	mbFollowingTabs = false;
	mbRestoringTabs = false;
	mbUpdatingInfo = false;
	msTreeMenuPlace.Init();
	mszRenaming.Init();
	maszCircuitNamesBefore.Init();
	mbCircuitNamesRecorded = false;
	mcSettings.Init();
	mcImportProgress.Init();
	mszStartupImport.Init();
	mbListingSubcircuits = false;
	mszLayoutFile.Init();
	mszKeymapFile.Init();
	mszChooserSelected.Init();
	memset(&msDialogLook, 0, sizeof(SDialogLook));
	OTMallocHeld<CLogicimCircuit>(mpLogicimCircuit);
	mcGoTo.Init(&mpLogicimCircuit);
	mcFaults.Init();
	mszFaultsProject.Init();
	meMarking = FM_None;
	mcUndo.Init(this);
	mbUndoStep = false;

	PostInit();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::Class(void)
{
	Transient();  //The UI is built by code: never saved.
	M_Pointer(mpWindow);
	U_Pointer(mpsData);
	M_Pointer(mpFontColours);
	M_Pointer(mpFont);
	M_Pointer(mpDimFont);
	M_Pointer(mpTheme);
	M_Pointer(mpPasteHistory);
	U_Pointer(msDialogLook.pcTheme);
	U_Pointer(msDialogLook.pcDimFont);
	U_Pointer(msDialogLook.pcWatcher);
	M_Embedded(mapIcons);
	M_Pointer(mpFileIcon);
	M_Pointer(mpCommands);
	M_Pointer(mpMenuBar);
	M_Pointer(mpSubcircuitTree);
	M_Pointer(mpFaultTree);
	M_Pointer(mpFaultMenu);
	M_Pointer(mpMarkText);
	M_Pointer(mpMarkReason);
	M_Pointer(mpTestPane);
	M_Pointer(mpTestName);
	M_Pointer(mpTestVolts);
	M_Pointer(mpTestReason);
	M_Pointer(mpTestFiles);
	U_String(mszSubcircuitShape);
	M_Pointer(mpCanvasMenu);
	M_Pointer(mpDock);
	M_Pointer(mpCircuitPane);
	U_String(mszLayoutFile);
	U_String(mszKeymapFile);
	M_Pointer(mpSettingsDialog);
	M_Pointer(mpRecentMenu);
	M_Pointer(mpEnterItem);
	M_Pointer(mpPropertiesItem);
	M_Pointer(mpSwitchItem);
	U_Unknown(SFloat64Vec2, msMenuPosition);
	M_Pointer(mpSimulationTree);
	U_Unknown(CArrayChars, maszSimulationPaths);
	U_String(mszSimulationShape);
	U_String(mszSimulationName);
	U_Unknown(CLogicimNavigationHistory, mcHistory);
	U_Bool(mbNavigating);
	M_Pointer(mpCircuit);
	M_Embedded(maTabPanes);
	M_Embedded(maTabCanvases);
	U_Size(muiActiveTab);
	U_Size(muiTabsMade);
	U_Bool(mbFollowingTabs);
	U_Bool(mbRestoringTabs);
	U_Bool(mbUpdatingInfo);
	M_Pointer(mpNewTabItem);
	M_Pointer(mpTreeMenu);
	U_Unknown(CLogicimGoTo, mcGoTo);
	U_Unknown(CRevealingUndo, mcUndo);
	U_Bool(mbUndoStep);
	M_Pointer(mpGoToDialog);
	U_Unknown(SCircuitPlace, msTreeMenuPlace);
	U_String(mszRenaming);
	M_Pointer(mpRenameName);
	M_Pointer(mpRenameReason);
	U_Unknown(CArrayChars, maszCircuitNamesBefore);
	U_Bool(mbCircuitNamesRecorded);
	M_Pointer(mpSubcircuitMenu);
	M_Pointer(mpSubcircuitInfo);
	M_Pointer(mpSimulationInfo);
	M_Pointer(mpViewPathInfo);
	M_Pointer(mpMouseXInfo);
	M_Pointer(mpMouseYInfo);
	M_Pointer(mpZoomInfo);
	M_Pointer(mpMessageInfo);
	M_Pointer(mpLogicimCircuit);
	M_Pointer(mpDialog);
	M_Pointer(mpMessageDialog);
	M_Pointer(mpComponentChooser);
	M_Pointer(mpFileChooser);
	M_Pointer(mpImportDialog);
	U_Unknown(CLogicimImportProgress, mcImportProgress);
	U_Unknown(CLogicimSettings, mcSettings);
	U_String(mszStartupImport);
	U_Bool(mbListingSubcircuits);
	U_String(mszChooserSelected);
	U_Int32(miSimulationCount);
	U_Size(muiQueuedRecent);
	U_Bool(mbRunning);
	U_Bool(mbRanLastTick);
	U_Data(float64, mfNanosecondsPerMillisecond);
}


//////////////////////////////////////////////////////////////////////////
//
// The window's widgets and LogiCim's circuit.  Free still frees whatever
// was made when this fails.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::Setup(Ptr<CWindow> pWindow, SLogicimWindowData* psData, const char* szFontFilename, const char* szIconDirectory, const char* szPropagationTimes, const char* szCircuitFontDirectory)
{
	CColourFormatHelper		cFormat;
	Ptr<CGridContainer>		pGrid;
	Ptr<CFont>				pWhite;

	mpWindow = pWindow;
	mpsData = psData;
	mpsData->pcContent = this;
	mpsData->eDialog = LDG_None;

	pWindow->GetColourFormat(&cFormat);
	if (!mpLogicimCircuit->Setup(szPropagationTimes, szCircuitFontDirectory, cFormat.meOrder))
	{
		return false;
	}
	mpLogicimCircuit->GetEditor()->SetListener(this);

	//The font is white and coloured as it is drawn.
	pWhite = GenerateFont(szFontFilename, "Inter 13px", 13.0f, cFormat.meOrder);
	if (pWhite.IsNull())
	{
		return false;
	}
	//The content holds the font colours and the theme; the widgets only hold their parts.
	OTMallocHeld<CFontColours>(mpFontColours, pWhite);
	mpDimFont = mpFontColours->GetFont(LOGICIM_DIM_TEXT);

	if (!LoadIcons(szIconDirectory))
	{
		return false;
	}
	CreateLooks();
	OTMallocHeld<CPasteHistoryDialog>(mpPasteHistory, pWindow, &msDialogLook, mpFont);
	pWindow->GetClipboard()->GetHistory()->SetChooser(&mpPasteHistory);
	OTMallocHeld<CLogicimTestPane>(mpTestPane, mpWindow, mpTheme, mpFontColours, &mpLogicimCircuit);
	AddCommands();
	pWindow->SetCommands(mpCommands);
	pWindow->SetToolTips(OTMalloc<CToolTips>(pWindow, mpTheme));
	pWindow->SetCloseApprover(this, &CLogicimWindowContent::RequestExit);  //The close button asks to save the changes.

	pGrid = OTMalloc<CGridContainer>(pWindow);
	pWindow->SetContainer(pGrid);
	pGrid->AddComponent(CreateMenuBar(), 0, 0, 1, 1, 1, 0);
	pGrid->AddComponent(CreateToolbar(), 0, 1, 1, 1, 1, 0);
	pGrid->AddComponent(CreateLine(-1, 1, mpTheme->GetColour(TC_Editor)), 0, 2, 1, 1, 1, 0);
	pGrid->AddComponent(CreateEditor(), 0, 3, 1, 1, 1, 1);
	pGrid->AddComponent(CreateLine(-1, 1, mpTheme->GetColour(TC_Editor)), 0, 4, 1, 1, 1, 0);
	pGrid->AddComponent(CreateStatusBar(), 0, 5, 1, 1, 1, 0);

	//Like Logicim the project starts with a top level subcircuit and a simulation of it.  The subcircuits and the
	//simulation are listed by UpdateInfo.
	miSimulationCount = 1;
	UpdateInfo();
	Zoom(1.0f);

	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::Free(void)
{
	//An object's memory is freed without its destructor running so the content takes itself off the widgets still
	//here.  The widgets, the theme, the fonts and the circuit are freed with the content's pointers.
	if (mpWindow.IsNotNull())
	{
		mpWindow->CancelPosted(this);
		if (mpDock.IsNotNull())
		{
			mpDock->SetListener(NULL);
		}
		mpWindow->ClearCloseApprover();
		mpWindow->SetCommands(NULL);
		mpWindow->SetToolTips(NULL);
		if (mpPasteHistory.IsNotNull())
		{
			mpWindow->GetClipboard()->GetHistory()->SetChooser(NULL);
		}
	}
	if (mpSubcircuitTree.IsNotNull())
	{
		mpSubcircuitTree->GetSelectionEvent()->Remove(this);
	}
	if (mpTreeMenu.IsNotNull())
	{
		mpTreeMenu->GetItemClickEvent()->Remove(this);
	}
	if (mpCanvasMenu.IsNotNull())
	{
		mpCanvasMenu->GetItemClickEvent()->Remove(this);
	}
	if (mpSimulationTree.IsNotNull())
	{
		mpSimulationTree->GetActivationEvent()->Remove(this);
	}
	if (mpsData)
	{
		mpsData->pcContent = NULL;
	}

	mszStartupImport.Kill();
	mcImportProgress.Kill();
	mcSettings.Kill();
	mszLayoutFile.Kill();
	mszKeymapFile.Kill();
	mszChooserSelected.Kill();
	mszSimulationName.Kill();
	mcHistory.Kill();
	mcGoTo.Kill();
	mcFaults.Kill();
	mszFaultsProject.Kill();
	mcUndo.Kill();
	maszCircuitNamesBefore.Kill();
	mszRenaming.Kill();
	msTreeMenuPlace.Kill();
	mszSimulationShape.Kill();
	mszSubcircuitShape.Kill();
	maszSimulationPaths.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The editor's project changed (an edit, a move, an undo): the panes, tabs
// and status follow it.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ProjectChanged(void)
{
	if (!mbUpdatingInfo && mpSubcircuitInfo.IsNotNull())
	{
		UpdateInfo();
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::UpdateInfo(void)
{
	CChars	sz;

	mbUpdatingInfo = true;
	mpMessageInfo->SetText("");  //What undo said is said again by undo, after it updates the info.
	FollowRenamedCircuit();
	ListSubcircuits();
	ListSimulation();
	FollowSubcircuitCommands();
	FollowProjectFaults();
	mpTestPane->Follow();

	sz.Init("Subcircuit: ");
	sz.Append(GetEditedCircuitName());
	mpSubcircuitInfo->SetText(sz.Text());
	sz.Kill();
	FollowTabPlaces();
	UpdateTabTitles();
	UpdateWindowTitle();

	sz.Init("Simulation: ");
	if (!mszSimulationName.Empty())
	{
		sz.Append(mszSimulationName.Text());
	}
	else if (mpLogicimCircuit->GetEditor()->GetTopCircuit() != NULL)
	{
		sz.Append(mpLogicimCircuit->GetEditor()->GetTopCircuit()->GetTypeName());
	}
	mpSimulationInfo->SetText(sz.Text());
	sz.Kill();

	sz.Init("View Path: ");
	if (mpLogicimCircuit->GetEditor()->GetViewPath() != NULL)
	{
		mpLogicimCircuit->GetEditor()->GetViewPath()->AppendDescription(&sz);
	}
	if (mbRunning)
	{
		sz.Append(" (running)");
	}
	mpViewPathInfo->SetText(sz.Text());
	sz.Kill();
	mbUpdatingInfo = false;
}


//////////////////////////////////////////////////////////////////////////
//
// "Audio Board.xml - LogiCim", or "Audio Clock.xml in Audio Board.xml -
// LogiCim" while the circuit edited is in a file the project includes;
// only LogiCim for a project without a file.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::UpdateWindowTitle(void)
{
	CChars			sz;
	CCircuitView*	pcCircuit;
	const char*		szFilename;

	sz.Init();
	pcCircuit = mpLogicimCircuit->GetEditor()->GetCircuit();
	szFilename = mpLogicimCircuit->GetFilename();
	if ((pcCircuit != NULL) && !pcCircuit->GetFile()->IsOwn())
	{
		pcCircuit->GetFile()->AppendName(&sz);
		sz.Append(StrEmpty(szFilename) ? " - " : " in ");
	}
	if (!StrEmpty(szFilename))
	{
		sz.Append(FindPathFileName(szFilename));
		sz.Append(" - ");
	}
	sz.Append("LogiCim");
	mpWindow->SetWindowTitle(sz.Text());
	sz.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Appends f to one decimal place, like Logicim's "%.1f".
//
//////////////////////////////////////////////////////////////////////////
void AppendTenths(CChars* psz, float32 f)
{
	int32	iTenths;

	if (f < 0.0f)
	{
		iTenths = (int32)(-f * 10.0f + 0.5f);
		if (iTenths != 0)
		{
			psz->Append("-");
		}
	}
	else
	{
		iTenths = (int32)(f * 10.0f + 0.5f);
	}
	psz->Append(iTenths / 10);
	psz->Append(".");
	psz->Append(iTenths % 10);
}


//////////////////////////////////////////////////////////////////////////
//
// x and y are relative to the circuit's top left.  Shown in grid units,
// as Logicim does.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::PointerOverCircuit(int x, int y)
{
	CChars			sz;
	SFloat64Vec2	sScreen;
	SFloat64Vec2	sGrid;

	sScreen.Init(x, y);
	mpCircuit->GetCircuitDraw()->GetViewport()->ScreenToGrid(&sGrid, &sScreen);

	sz.Init("X ");
	AppendTenths(&sz, (float32)sGrid.x);
	mpMouseXInfo->SetText(sz.Text());
	sz.Kill();

	sz.Init("Y ");
	AppendTenths(&sz, (float32)sGrid.y);
	mpMouseYInfo->SetText(sz.Text());
	sz.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::Zoom(float32 fZoom)
{
	mpCircuit->GetCircuitDraw()->SetZoom(fZoom);
	ShowZoom();
}


//////////////////////////////////////////////////////////////////////////
//
// Zoom to Fit All fits the whole circuit on the canvas, Zoom to Fit
// Selection the selection.  Nothing to fit leaves the zoom as it is.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ZoomToFit(bool bSelection)
{
	CCircuitEditor*		pcEditor;
	SFloat64Bounds		sBox;
	bool				bHasBounds;

	pcEditor = mpLogicimCircuit->GetEditor();
	if (bSelection)
	{
		bHasBounds = pcEditor->GetSelection()->GetBoundingBox(&sBox);
	}
	else
	{
		bHasBounds = (pcEditor->GetCircuit() != NULL) && pcEditor->GetCircuit()->GetBoundingBox(&sBox);
	}

	if (bHasBounds)
	{
		mpCircuit->GetCircuitDraw()->ZoomToFit(&sBox);
		ShowZoom();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The status bar's zoom.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ShowZoom(void)
{
	CChars	sz;

	sz.Init("Z ");
	AppendTenths(&sz, mpCircuit->GetCircuitDraw()->GetZoom());
	if (!sz.Equals(mpZoomInfo->GetText()))
	{
		mpZoomInfo->SetText(sz.Text());
	}
	sz.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Shows the properties of the hovered or selected component from a
// posted call, as the Properties action does.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::EditProperties(void)
{
	PostDialog(LDG_Properties);
}


//////////////////////////////////////////////////////////////////////////
//
// A command for each action, run by its menu items, tool buttons and
// keys, then the keys with no menu item: Ctrl+Alt+Z and Ctrl+Alt+Shift+Z
// undo and redo a change at a time, and Alt+Backspace leaves the
// subcircuit entered, as KiCad's Leave Sheet.  File's Clear Recent
// Projects and Settings (Control+Alt+S, as IntelliJ IDEA's), Window's
// Reset Window Layout, View's tool windows and View's Back and Forward
// (Ctrl+Alt+Left and Right, as the HCP65 IDE's) and Go To (Ctrl+N) have
// no buttons.  Then a
// command to place each library component, and the keys over the circuit
// (see AddCircuitKeys).
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::AddCommands(void)
{
	int					i;
	Ptr<CCommand>		pCommand;
	SLogicimActionDesc*	psAction;

	OTMallocHeld<CCommandSet>(mpCommands);
	for (i = 0; i < NUM_LOGICIM_ACTIONS; i++)
	{
		psAction = &gasLogicimActions[i];
		pCommand = mpCommands->Add(psAction->szCommand, psAction->szName, psAction->szKeys, mapIcons.Get(i), this, &CLogicimWindowContent::ActionCommand);
		pCommand->SetStandardCommand(psAction->eStandard);
	}
	mpCommands->Find("Edit.Undo")->SetEnabledCheck(this, &CLogicimWindowContent::CanUndo);
	mpCommands->Find("Edit.Redo")->SetEnabledCheck(this, &CLogicimWindowContent::CanRedo);
	mpCommands->Find("File.ConvertAgain")->SetEnabledCheck(this, &CLogicimWindowContent::CanConvertAgain);

	mpCommands->Add("Edit.StepUndo", "Undo Step", "Control+Alt+Z", Ptr<CImageCel>(), this, &CLogicimWindowContent::StepUndo);
	mpCommands->Add("Edit.StepRedo", "Redo Step", "Control+Alt+Shift+Z", Ptr<CImageCel>(), this, &CLogicimWindowContent::StepRedo);
	mpCommands->Add("Circuit.LeaveSubcircuit", "Leave Subcircuit", "Alt+Backspace", Ptr<CImageCel>(), this, &CLogicimWindowContent::LeaveSubcircuit);
	mpCommands->Add("File.ClearRecentProjects", "Clear Recent Projects", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::QueueClearRecentProjects);
	mpCommands->Add("Window.ResetLayout", "Reset Window Layout", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::ResetLayout);
	mpCommands->Add("Simulation.Power", "Power On/Off", "Control+Shift+P", Ptr<CImageCel>(), this, &CLogicimWindowContent::SwitchPower);
	mpCommands->Add("Simulation.PowerUpZero", "Power Up at Zero", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::PowerUpZero)->SetCheckedCheck(this, &CLogicimWindowContent::IsPowerUpZero);
	mpCommands->Add("Simulation.PowerUpRandom", "Power Up Random", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::PowerUpRandom)->SetCheckedCheck(this, &CLogicimWindowContent::IsPowerUpRandom);
	mpCommands->Add("Simulation.PowerUpHalfSupply", "Power Up at Half Supply", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::PowerUpHalfSupply)->SetCheckedCheck(this, &CLogicimWindowContent::IsPowerUpHalfSupply);
	mpCommands->Add("Simulation.NextPowerUpSeed", "Next Power-Up Seed", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::NextPowerUpSeed);
	mpCommands->Add("Window.NewTab", "New Tab", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::NewTab);
	mpCommands->Add("File.Settings", "Settings...", "Control+Alt+S", Ptr<CImageCel>(), this, &CLogicimWindowContent::RequestSettings);
	mpCommands->Add("View.Subcircuits", "Subcircuits", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::ShowSubcircuits);
	mpCommands->Add("View.Faults", "Faults", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::ShowFaults);
	mpCommands->Add("Check.Faults", "Check for Faults", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::CheckForFaults)->SetEnabledCheck(this, &CLogicimWindowContent::CanCheckForFaults);
	mpCommands->Add("Check.FolderFaults", "Check Folder for Faults...", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::RequestCheckFolder);
	mpCommands->Add("Check.MarkRecorded", "Mark Fault as Recorded...", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::MarkFaultRecorded)->SetEnabledCheck(this, &CLogicimWindowContent::CanMarkFault);
	mpCommands->Add("Check.MarkNotAFault", "Mark as Not a Fault...", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::MarkNotAFault)->SetEnabledCheck(this, &CLogicimWindowContent::CanMarkFault);
	mpCommands->Add("Check.RemoveMark", "Remove Fault's Mark", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::RemoveFaultMark)->SetEnabledCheck(this, &CLogicimWindowContent::CanRemoveFaultMark);
	mpCommands->Add("Edit.Move", "Move", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::Move);
	mpCommands->Add("View.Back", "Back", "Control+Alt+Cursor Left", Ptr<CImageCel>(), this, &CLogicimWindowContent::NavigateBack)->SetEnabledCheck(this, &CLogicimWindowContent::CanGoBack);
	mpCommands->Add("View.GoTo", "Go To...", "Control+N", Ptr<CImageCel>(), this, &CLogicimWindowContent::RequestGoTo);
	mpCommands->Add("View.Forward", "Forward", "Control+Alt+Cursor Right", Ptr<CImageCel>(), this, &CLogicimWindowContent::NavigateForward)->SetEnabledCheck(this, &CLogicimWindowContent::CanGoForward);
	mpCommands->Add("Edit.RenameSubcircuit", "Rename Subcircuit...", "Shift+F6", Ptr<CImageCel>(), this, &CLogicimWindowContent::RenameFocussedSubcircuit)->SetEnabledCheck(this, &CLogicimWindowContent::CanRenameFocussedSubcircuit);
	mpCommands->Add("Subcircuits.RenameSubcircuit", "Rename Subcircuit...", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::RenameMenuSubcircuit)->SetEnabledCheck(this, &CLogicimWindowContent::CanRenameMenuSubcircuit);
	mpCommands->Add("Document.RenameSubcircuit", "Rename Subcircuit...", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::RenameTabSubcircuit)->SetEnabledCheck(this, &CLogicimWindowContent::CanRenameTabSubcircuit);
	mpCommands->Add("Edit.MoveSubcircuitToFile", "Move Subcircuit to its Own File...", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::MoveFocussedSubcircuit)->SetEnabledCheck(this, &CLogicimWindowContent::CanMoveFocussedSubcircuit);
	mpCommands->Add("Edit.RemoveIncludedFile", "Remove Included File", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::RemoveFocussedInclude)->SetEnabledCheck(this, &CLogicimWindowContent::CanRemoveFocussedInclude);
	mpCommands->Add("Subcircuits.MoveSubcircuitToFile", "Move Subcircuit to its Own File...", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::MoveMenuSubcircuit)->SetEnabledCheck(this, &CLogicimWindowContent::CanMoveMenuSubcircuit);
	mpCommands->Add("Subcircuits.RemoveIncludedFile", "Remove Included File", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::RemoveMenuInclude)->SetEnabledCheck(this, &CLogicimWindowContent::CanRemoveMenuInclude);
	mpCommands->Add("Document.MoveSubcircuitToFile", "Move Subcircuit to its Own File...", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::MoveTabSubcircuit)->SetEnabledCheck(this, &CLogicimWindowContent::CanMoveTabSubcircuit);
	mpCommands->Add("Document.RemoveIncludedFile", "Remove Included File", "", Ptr<CImageCel>(), this, &CLogicimWindowContent::RemoveTabInclude)->SetEnabledCheck(this, &CLogicimWindowContent::CanRemoveTabInclude);
	AddTestCommands();
	AddPlaceCommands();
	AddCircuitKeys();
}


//////////////////////////////////////////////////////////////////////////
//
// Place.<XML name> for each library component an action doesn't already
// place (Add Splitter is Place.Splitter), so each can have keys, over the
// circuit or everywhere.  They're given in the component chooser, not
// listed in Settings' Keymap.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::AddPlaceCommands(void)
{
	SComponentLibrary*	psLibrary;
	size				uiLibrary;
	size				uiEntry;
	int					i;
	bool				bPlaced;
	CChars				szName;
	CChars				szCaption;
	Ptr<CCommand>		pCommand;

	for (uiLibrary = 0; uiLibrary < NumComponentLibraries(); uiLibrary++)
	{
		psLibrary = GetComponentLibrary(uiLibrary);
		for (uiEntry = 0; uiEntry < psLibrary->uiNumEntries; uiEntry++)
		{
			bPlaced = false;
			for (i = 0; i < NUM_LOGICIM_ACTIONS; i++)
			{
				bPlaced |= StringCompare(gasLogicimActions[i].szPlaced, psLibrary->asEntries[uiEntry].szXMLName) == 0;
			}
			if (!bPlaced)
			{
				szName.Init("Place.");
				szName.Append(psLibrary->asEntries[uiEntry].szXMLName);
				szCaption.Init("Add ");
				szCaption.Append(psLibrary->asEntries[uiEntry].szName);
				pCommand = mpCommands->Add(szName.Text(), szCaption.Text(), "", Ptr<CImageCel>(), this, &CLogicimWindowContent::PlaceCommand);
				pCommand->SetContext(LOGICIM_CIRCUIT_CONTEXT);
				pCommand->AllowContext(COMPONENT_INPUT_GLOBAL_CONTEXT);
				pCommand->SetListedInKeymap(false);
				szCaption.Kill();
				szName.Kill();
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The keys over the circuit (gasLogicimCircuitKeys): each command they're
// for can have keys there too.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::AddCircuitKeys(void)
{
	size			i;
	Ptr<CCommand>	pCommand;

	for (i = 0; i < sizeof(gasLogicimCircuitKeys) / sizeof(gasLogicimCircuitKeys[0]); i++)
	{
		pCommand = mpCommands->Find(gasLogicimCircuitKeys[i].szCommand);
		if (!pCommand->IsContextAllowed(LOGICIM_CIRCUIT_CONTEXT))
		{
			pCommand->AllowContext(LOGICIM_CIRCUIT_CONTEXT);
		}
		pCommand->AddDefaultKeys(gasLogicimCircuitKeys[i].szKeys, LOGICIM_CIRCUIT_CONTEXT);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The command that places the library component of that XML name (an
// action's, as Add Splitter, or its own Place.<XML name>), or with
// bSubcircuit an instance of the subcircuit of that type name
// (Place.Subcircuit.<type name>).  NULL if there's none.
//
//////////////////////////////////////////////////////////////////////////
Ptr<CCommand> FindLogicimPlaceCommand(CCommandSet* pcCommands, const char* szName, bool bSubcircuit)
{
	size			uiAction;
	CChars			szCommand;
	Ptr<CCommand>	pCommand;

	if (!bSubcircuit)
	{
		uiAction = FindStringInTable(szName, &gasLogicimActions[0].szPlaced, sizeof(gasLogicimActions[0]), NUM_LOGICIM_ACTIONS);
		if (uiAction != ARRAY_ELEMENT_NOT_FOUND)
		{
			return pcCommands->Find(gasLogicimActions[uiAction].szCommand);
		}
	}
	szCommand.Init(bSubcircuit ? LOGICIM_PLACE_SUBCIRCUIT : "Place.");
	szCommand.Append(szName);
	pCommand = pcCommands->Find(szCommand.Text());
	szCommand.Kill();
	return pCommand;
}


//////////////////////////////////////////////////////////////////////////
//
// The circuit's keys work over it unless a text field has the focus (see
// CCircuitCanvas::GetKeyContext): the input has to know of them before
// they're read or bound.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::AddKeyContexts(CComponentInput* pcInput)
{
	pcInput->AddContext(LOGICIM_CIRCUIT_CONTEXT, NULL, true);
}


//////////////////////////////////////////////////////////////////////////
//
// Place.<XML name>: that component, as Add Component would place it.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::PlaceCommand(CCommand* pcCommand)
{
	PlaceComponent(&pcCommand->GetName()[strlen("Place.")], false);
}


//////////////////////////////////////////////////////////////////////////
//
// Edit, Move: the selection, or the component under the pointer, follows
// the pointer until a click puts it down.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::Move(void)
{
	mpLogicimCircuit->GetEditor()->StartMove();
}


//////////////////////////////////////////////////////////////////////////
//
// An action's command: the action of that name.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::ActionCommand(CCommand* pcCommand)
{
	int		i;

	for (i = 0; i < NUM_LOGICIM_ACTIONS; i++)
	{
		if (StringCompare(gasLogicimActions[i].szCommand, pcCommand->GetName()) == 0)
		{
			DoAction((ELogicimAction)i);
			return;
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Undo and Redo can run when there is something to undo or redo and no
// edit is in progress.  The steps are Ctrl+Alt+Z and Ctrl+Alt+Shift+Z.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicimWindowContent::CanUndo(void) { return mpLogicimCircuit->GetEditor()->CanUndo(); }
bool CLogicimWindowContent::CanRedo(void) { return mpLogicimCircuit->GetEditor()->CanRedo(); }
void CLogicimWindowContent::StepUndo(void) { Undo(true); }
void CLogicimWindowContent::StepRedo(void) { Redo(true); }


//////////////////////////////////////////////////////////////////////////
//
// The view, dialog and editing actions work, the rest are logged.  A
// dialog (see SLogicimActionDesc) is shown from a posted call.
// Logicim's add actions don't do anything yet; here those for a component
// place one.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::DoAction(ELogicimAction eAction)
{
	Ptr<CCircuitCanvasDraw>	pDraw;
	CCircuitEditor*			pcEditor;

	pDraw = mpCircuit->GetCircuitDraw();
	pcEditor = mpLogicimCircuit->GetEditor();
	if (gasLogicimActions[eAction].eDialog != LDG_None)
	{
		PostDialog(gasLogicimActions[eAction].eDialog);
		return;
	}
	if (gasLogicimActions[eAction].szPlaced != NULL)
	{
		PlaceComponent(gasLogicimActions[eAction].szPlaced, false);
		return;
	}

	switch (eAction)
	{
	case LA_RotateLeft:
		pcEditor->RotateLeft();
		break;
	case LA_RotateRight:
		pcEditor->RotateRight();
		break;
	case LA_FlipHorizontally:
		pcEditor->FlipHorizontally();
		break;
	case LA_FlipVertically:
		pcEditor->FlipVertically();
		break;
	case LA_Undo:
		Undo(false);
		break;
	case LA_Redo:
		Redo(false);
		break;
	case LA_Delete:
		if (mpTestPane->IsTableFocussed())
		{
			mpTestPane->ClearSelectedCell();
		}
		else
		{
			pcEditor->Delete();
		}
		break;
	case LA_RunSimulation:
		mbRunning = true;
		UpdateInfo();
		break;
	case LA_PauseSimulation:
		mbRunning = false;
		UpdateInfo();
		break;
	case LA_ResetSimulation:
		mpLogicimCircuit->Reset();
		UpdateInfo();
		break;
	case LA_DefaultSpeed:
		mfNanosecondsPerMillisecond = LOGICIM_DEFAULT_SPEED;
		break;
	case LA_IncreaseSpeed:
		mfNanosecondsPerMillisecond *= 2;
		break;
	case LA_DecreaseSpeed:
		mfNanosecondsPerMillisecond /= 2;
		break;
	case LA_TogglePointView:
		pDraw->SetGrid(!pDraw->IsGrid());
		break;
	case LA_ZoomIn:
		Zoom(pDraw->GetZoom() + 1.0f);
		break;
	case LA_ZoomOut:
		Zoom(pDraw->GetZoom() - 1.0f);
		break;
	case LA_ResetZoom:
		Zoom(1.0f);
		break;
	case LA_ZoomFitAll:
		ZoomToFit(false);
		break;
	case LA_ZoomFitSelection:
		ZoomToFit(true);
		break;
	case LA_ViewSimulationTree:
		ShowSimulationTree();
		break;
	case LA_Exit:
		if (RequestExit())
		{
			mpWindow->Stop();
		}
		break;
	default:
		gcLogger.Info2(gasLogicimActions[eAction].szName, " isn't done yet.", NULL);
		break;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Runs the simulation on by the time since the last tick, scaled by the
// speed, and paints the window again if anything happened in it.  The
// window waits for events between ticks, so a running simulation asks to
// be ticked again.  The time before the simulation started running isn't
// simulated.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::Tick(int64 iUpdateTimeInMilliseconds)
{
	//A canvas fitted as it was first drawn (a new tab's) zoomed after its zoom was shown.
	ShowZoom();

	//Once the window is laid out, so the import is zoomed to fit the canvas: posted, as its progress is a dialog.
	if (!mszStartupImport.Empty())
	{
		mpWindow->Post(this, &CLogicimWindowContent::ImportAtStartup);
	}
	if (TickTest())
	{
		mbRanLastTick = false;
		return;
	}
	if (mbRunning)
	{
		if (mbRanLastTick && mpLogicimCircuit->Run(NanosecondsToTime(iUpdateTimeInMilliseconds * mfNanosecondsPerMillisecond)))
		{
			//The circuit canvas is drawn every paint.
			mpWindow->RequestPaint();
		}
		mpWindow->RequestTick(LOGICIM_SIMULATION_TICK_MILLISECONDS);
	}
	mbRanLastTick = mbRunning;
}


//////////////////////////////////////////////////////////////////////////
//
// The board's power switch: the selected supplies, or all of them (see
// CCircuitEditor::SwitchPower).
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::SwitchPower(void)
{
	if (mpLogicimCircuit->GetEditor()->SwitchPower())
	{
		mpWindow->RequestPaint();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// What chips remember as their power comes, the project's setting (see
// CCircuitViews); it takes effect as the simulation is next reset.  The
// next seed gives another random power up.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::PowerUpZero(void) { mpLogicimCircuit->GetEditor()->SetPowerUp(PUS_Zero, mpLogicimCircuit->GetEditor()->GetCircuits()->GetPowerUpSeed()); }
void CLogicimWindowContent::PowerUpRandom(void) { mpLogicimCircuit->GetEditor()->SetPowerUp(PUS_Random, mpLogicimCircuit->GetEditor()->GetCircuits()->GetPowerUpSeed()); }
void CLogicimWindowContent::PowerUpHalfSupply(void) { mpLogicimCircuit->GetEditor()->SetPowerUp(PUS_HalfSupply, mpLogicimCircuit->GetEditor()->GetCircuits()->GetPowerUpSeed()); }
void CLogicimWindowContent::NextPowerUpSeed(void) { mpLogicimCircuit->GetEditor()->SetPowerUp(mpLogicimCircuit->GetEditor()->GetCircuits()->GetPowerUpState(), mpLogicimCircuit->GetEditor()->GetCircuits()->GetPowerUpSeed() + 1); }
bool CLogicimWindowContent::IsPowerUpZero(void) { return mpLogicimCircuit->GetEditor()->GetCircuits()->GetPowerUpState() == PUS_Zero; }
bool CLogicimWindowContent::IsPowerUpRandom(void) { return mpLogicimCircuit->GetEditor()->GetCircuits()->GetPowerUpState() == PUS_Random; }
bool CLogicimWindowContent::IsPowerUpHalfSupply(void) { return mpLogicimCircuit->GetEditor()->GetCircuits()->GetPowerUpState() == PUS_HalfSupply; }


//////////////////////////////////////////////////////////////////////////
//
// Ctrl+Z, or the menu's Undo, goes back to before the last change that
// wasn't only to the selection; bStep (Ctrl+Alt+Z) goes back one change.
// The simulation goes back with the circuit, but keeps running or paused.
// A change made somewhere not in view is shown by the first press and
// undone by the second (see PressUndo).
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::Undo(bool bStep) { PressUndo(false, bStep); }


//////////////////////////////////////////////////////////////////////////
//
// Ctrl+Shift+Z, or the menu's Redo; bStep is Ctrl+Alt+Shift+Z.  As Undo.
//
//////////////////////////////////////////////////////////////////////////
void CLogicimWindowContent::Redo(bool bStep) { PressUndo(true, bStep); }


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
Ptr<CWindowTheme> CLogicimWindowContent::GetTheme(void) const { return mpTheme; }
CLogicimSettings* CLogicimWindowContent::GetSettings(void) { return &mcSettings; }
Ptr<CDockManager> CLogicimWindowContent::GetDock(void) const { return mpDock; }
CLogicimCircuit* CLogicimWindowContent::GetLogicimCircuit(void) { return &mpLogicimCircuit; }
Ptr<CMenuContainer> CLogicimWindowContent::GetRecentMenu(void) const { return mpRecentMenu; }
Ptr<CMenuBar> CLogicimWindowContent::GetMenuBar(void) const { return mpMenuBar; }
float32 CLogicimWindowContent::GetZoom(void) { return mpCircuit->GetCircuitDraw()->GetZoom(); }
