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
#ifndef __LOGICIM_WINDOW_CONTENT_H__
#define __LOGICIM_WINDOW_CONTENT_H__
#include "BaseLib/ArrayInt.h"
#include "BaseLib/Chars.h"
#include "BaseLib/Mutex.h"
#include "SupportLib/Font.h"
#include "SupportLib/FontColours.h"
#include "WindowLib/Window.h"
#include "WindowLib/GridContainer.h"
#include "WindowLib/ScrollPane.h"
#include "WindowLib/ListContainer.h"
#include "WindowLib/PasteHistoryDialog.h"
#include "WindowLib/MenuBar.h"
#include "WindowLib/Button.h"
#include "WindowLib/CommandSet.h"
#include "WindowLib/Label.h"
#include "WindowLib/TextField.h"
#include "WindowLib/Toolbar.h"
#include "WindowLib/StatusBar.h"
#include "LogicimWindowData.h"
#include "WindowLib/MessageDialog.h"
#include "WindowLib/ProgressDialog.h"
#include "CircuitCanvas.h"
#include "LogicimCircuit.h"
#include "LogicimSettings.h"
#include "WindowLib/DockManager.h"
#include "WindowLib/SettingsDialog.h"
#include "WindowLib/KeymapPage.h"
#include "WindowLib/TreeContainer.h"
#include "LogicimFaults.h"
#include "LogicimGoTo.h"
#include "WindowLib/RevealingUndo.h"
#include "LogicimNavigationHistory.h"


//What a toolbar button or menu item does.  The buttons and menu items are those of Logicim's window.
enum ELogicimAction
{
	LA_NewProject,
	LA_LoadProject,
	LA_SaveProject,
	LA_NewSimulation,
	LA_ResetSimulation,
	LA_RunSimulation,
	LA_PauseSimulation,
	LA_DefaultSpeed,
	LA_IncreaseSpeed,
	LA_DecreaseSpeed,
	LA_RotateLeft,
	LA_RotateRight,
	LA_FlipHorizontally,
	LA_FlipVertically,
	LA_TogglePointView,
	LA_ZoomIn,
	LA_ZoomOut,
	LA_ResetZoom,
	LA_SelectZoom,
	LA_ZoomFitAll,
	LA_ZoomFitSelection,
	LA_ViewSimulationTree,
	LA_AddComponent,
	LA_AddTrace,
	LA_AddSplitter,
	LA_AddTunnel,
	LA_AddConnection,
	LA_AddPower,
	LA_AddLabel,
	LA_AddSubcircuit,
	LA_NewSubcircuit,
	LA_AddSubcircuitFromFile,
	LA_EditProperties,
	LA_Undo,
	LA_Redo,
	LA_Cut,
	LA_Copy,
	LA_Paste,
	LA_Duplicate,
	LA_Delete,
	LA_ImportKicadSchematic,
	LA_ConvertAgain,
	LA_ConvertFolderAgain,
	LA_Exit,

	NUM_LOGICIM_ACTIONS
};


//Where Rename Subcircuit was asked for, which says the subcircuit it renames (see CLogicimWindowContent::GetRenameTarget).
enum ELogicimRenameFrom
{
	LRF_Focus,  //Shift+F6 or the Edit menu: the Subcircuits tree's selected subcircuit if it has the keys, else the one edited.
	LRF_SubcircuitMenu,  //The Subcircuits tree's menu: the subcircuit it was opened on.
	LRF_TabMenu,  //A tab's menu: the subcircuit the tab shows.
};


class CDialog;
class CFileChooser;
class CLogicimComponentChooser;
class CLogicimTestPane;
class CCircuitTestFiles;
class CLogicimWindowContent;
struct SFileChooserType;


//The dock panes' IDs in the layout file: the circuit (the one document, which can't be closed) and the tool windows.
#define LOGICIM_CIRCUIT_PANE		"Circuit"
#define LOGICIM_SUBCIRCUITS_PANE	"Subcircuits"
#define LOGICIM_SIMULATION_PANE		"Simulation"
#define LOGICIM_FAULTS_PANE			"Faults"
#define LOGICIM_TESTS_PANE			"Tests"
#define LOGICIM_PLACE_SUBCIRCUIT	"Place.Subcircuit."  //Before a subcircuit's type name, its Place command's name.
#define LOGICIM_CIRCUIT_CONTEXT		"Circuit"  //The keys over the circuit canvas, where bare letters place and turn components.


//Keeps how a KiCad import is going for the content to show in its dialog (see ShowImportProgress): the step last told, how many
//boards there are so far and how many steps have been told.  The steps are told by the threads that lay the boards'
//circuits out, several at once, and read by the window's, so they are kept under a mutex.
class CLogicimImportProgress : public CKicadSchemImportProgress
{
protected:
	CMutex	mcMutex;
	CChars	mszBoard;
	CChars	mszStage;
	int64	miBoards;
	int64	miSteps;

public:
	void	Init(void);
	void	Kill(void);
	void	Reset(void);  //Nothing told yet: another import begins.
	void	Progress(const char* szBoard, const char* szStage, size uiStep, size uiSteps) override;
	void	Get(CChars* pszText, int64* piDone, int64* piTotal);  //pszText is initialised.
};


//LogiCim's window, laid out like Logicim's in IntelliJ IDEA's new UI dark style.  From the top: the menu bar, the
//main toolbar (load and save, the simulation's controls, rotate and flip), then the editor between the view stripe on
//the left and the add stripe on the right, then the status bar.  The editor has the subcircuits' tool window on its
//left and the simulations' tool window below its circuit canvas.
//
//The dialogs (a component's properties, a new subcircuit, a new simulation) are native windows shown modally.
//
//A KiCad schematic's circuits are laid out on other threads (see CLogicimCircuit), which is most of an import.  While
//they are, a progress dialog over the window says which board and step was last told and how far along the import is,
//and its Cancel gives the import up, leaving the project as it was.
//
//The content is an object; keep it under the root, see Setup.  It holds the window, its widgets and LogiCim's circuit.
class CLogicimWindowContent : public CObject, public CDockManagerListener, public CCircuitEditorListener, public CRevealingUndoHost
{
CONSTRUCTABLE(CLogicimWindowContent);
DESTRUCTABLE(CLogicimWindowContent);
protected:
	Ptr<CWindow>			mpWindow;
	SLogicimWindowData*		mpsData;
	Ptr<CFontColours>		mpFontColours;
	Ptr<CFont>				mpFont;
	Ptr<CFont>				mpDimFont;
	Ptr<CWindowTheme>		mpTheme;
	SDialogLook				msDialogLook;
	Ptr<CPasteHistoryDialog>	mpPasteHistory;  //Paste from History (Control+Shift+V) in the dialogs' fields: what the clipboard's history chooses with.
	CArray<CImageCel>		mapIcons;  //One for each ELogicimAction, NULL if the action has no icon.
	Ptr<CImageCel>			mpFileIcon;  //Beside a file in the file chooser, Load Project's beside a folder.

	Ptr<CCommandSet>		mpCommands;  //The actions' commands, the window's.
	Ptr<CMenuBar>			mpMenuBar;
	Ptr<CMenuContainer>		mpCanvasMenu;  //The circuit canvas's right button menu, filled as it opens.
	Ptr<CMenuContainer>		mpRecentMenu;  //File, Recent Projects: an item for each recent project, or one saying there are none.
	Ptr<CMenuItem>			mpEnterItem;
	Ptr<CMenuItem>			mpPropertiesItem;
	Ptr<CMenuItem>			mpSwitchItem;  //Opens or closes the switch at msMenuPosition.
	SFloat64Vec2			msMenuPosition;
	Ptr<CDockManager>		mpDock;  //The circuit in the document well, the tool windows docked around it.
	Ptr<CDockPane>			mpCircuitPane;
	CChars					mszLayoutFile;  //Where the layout is kept, empty if it isn't.
	CChars					mszKeymapFile;  //Where the keys the user changed are kept, empty if they aren't.
	Ptr<CSettingsDialog>	mpSettingsDialog;  //File, Settings, while it's shown.
	Ptr<CTreeContainer>		mpSubcircuitTree;  //The circuits nothing uses, each with the circuits it uses under it.
	CChars					mszSubcircuitShape;  //The circuits it shows, to tell when they change.
	Ptr<CTreeContainer>		mpSimulationTree;  //The circuit simulated and the instances in it, nested.
	Ptr<CTreeContainer>		mpFaultTree;  //The faults of the project's schematics, each under its schematic.
	Ptr<CMenuContainer>		mpFaultMenu;
	Ptr<CTextField>			mpMarkText;  //In the dialog that marks a fault, while it's shown,
	Ptr<CLabel>				mpMarkReason;  //and why its text won't do, under it.
	EFaultMark				meMarking;  //What it marks the fault as.
	Ptr<CLogicimTestPane>	mpTestPane;  //The tests of the circuit simulated.
	Ptr<CTextField>			mpTestName;  //In the dialog that asks for a test's name, or a column's pins, while it's shown,
	Ptr<CTextField>			mpTestVolts;  //and what drives the column's pins high,
	Ptr<CLabel>				mpTestReason;  //and why what was typed won't do, under them.
	Ptr<CCircuitTestFiles>	mpTestFiles;  //While Run Folder's Tests runs them.
	CArrayChars				maszSimulationPaths;  //Each of its nodes' instance path, by the node's data.
	CChars					mszSimulationShape;  //The instances it shows, to tell when they change.
	bool					mbListingSubcircuits;  //While the tree is being remade, so its selection isn't an edit.
	Ptr<CCircuitCanvas>		mpCircuit;  //The tab edited's canvas.
	CArray<CDockPane>		maTabPanes;  //The tabs, the first the Circuit pane, which stays open.
	CArray<CCircuitCanvas>	maTabCanvases;
	size					muiActiveTab;
	size					muiTabsMade;  //For the next tab's pane's ID.
	bool					mbFollowingTabs;  //While FollowTabPlaces closes a tab, which updates the info again.
	bool					mbRestoringTabs;  //While RestoreTabs opens the tabs, each shown as it's made: none is switched to.
	bool					mbUpdatingInfo;  //While UpdateInfo runs, as a change it makes tells it again.
	Ptr<CMenuItem>			mpNewTabItem;  //The canvas menu's Open in New Tab, on a subcircuit instance.
	Ptr<CMenuContainer>		mpTreeMenu;  //The Simulation tree's menu: Open in New Tab.
	Ptr<CMenuContainer>		mpSubcircuitMenu;  //The Subcircuits tree's menu: Open in New Tab and Rename Subcircuit.
	SCircuitPlace			msTreeMenuPlace;  //The node the trees' menu was opened on.
	CChars					mszRenaming;  //The key of the subcircuit that Rename Subcircuit's dialog renames, or Move Subcircuit to its Own File's moves.
	Ptr<CTextField>			mpRenameName;  //Its Name, while it's shown.
	Ptr<CLabel>				mpRenameReason;  //Why the name won't do, under it.
	CArrayChars				maszCircuitNamesBefore;  //The circuits' names before an undo, a redo or a rename (see RecordCircuitNames).
	bool					mbCircuitNamesRecorded;
	Ptr<CLabel>				mpSubcircuitInfo;
	Ptr<CLabel>				mpSimulationInfo;
	Ptr<CLabel>				mpViewPathInfo;
	Ptr<CLabel>				mpMouseXInfo;
	Ptr<CLabel>				mpMouseYInfo;
	Ptr<CLabel>				mpZoomInfo;
	Ptr<CLabel>				mpMessageInfo;  //What undo has to say (see PressUndo); empty otherwise.

	Ptr<CLogicimCircuit>			mpLogicimCircuit;
	Ptr<CDialog>					mpDialog;  //The dialog being shown, NULL when none is.
	Ptr<CMessageDialog>				mpMessageDialog;  //The message being shown, NULL when none is.
	Ptr<CLogicimComponentChooser>	mpComponentChooser;
	Ptr<CFileChooser>				mpFileChooser;
	Ptr<CProgressDialog>			mpImportDialog;  //While a KiCad schematic's circuits are laid out, if the window is shown.
	CLogicimImportProgress			mcImportProgress;  //How the import is going, or the last one went.
	CLogicimSettings				mcSettings;  //Where Load Project and Import KiCad Schematic open.
	CChars							mszStartupImport;  //A KiCad schematic to import once laid out (LOGICIM_IMPORT), empty for none.
	CChars							mszChooserSelected;  //The component last chosen.
	CLogicimNavigationHistory		mcHistory;
	CLogicimGoTo					mcGoTo;  //What Go To finds.
	CLogicimFaults					mcFaults;  //What the Faults tool window lists,
	CChars							mszFaultsProject;  //and the project it's of: its file, and the schematic it was converted from.
	CRevealingUndo					mcUndo;  //Undo that shows a change out of view before undoing it.
	bool							mbUndoStep;  //The undo being pressed is Ctrl+Alt+Z's (or redo's), a step at a time.
	Ptr<CGoToDialog>				mpGoToDialog;  //While it's shown.  //The places Back and Forward go to.
	bool							mbNavigating;  //While Back or Forward moves, so the move isn't recorded as one.
	CChars							mszSimulationName;  //As New Simulation named it, empty for the circuit simulated's.
	int								miSimulationCount;
	size							muiQueuedRecent;  //The recent project chosen, loaded once its menu is done with the click.
	bool							mbRunning;
	bool							mbRanLastTick;  //The simulation ran in the last tick, so the time since it is simulated.
	float64							mfNanosecondsPerMillisecond;  //How fast the simulation runs.

public:
	void			Init(void);
	void			Class(void) override;
	void			Free(void) override;

	bool			Setup(Ptr<CWindow> pWindow, SLogicimWindowData* psData, const char* szFontFilename, const char* szIconDirectory, const char* szPropagationTimes, const char* szCircuitFontDirectory);

	void				PointerOverCircuit(int x, int y);
	void				Zoom(float32 fZoom);
	void				ZoomToFit(bool bSelection);
	void				EditProperties(void);
	void				Undo(bool bStep);
	void				Redo(bool bStep);
	void				StepUndo(void);
	void				StepRedo(void);
	bool				CanUndo(void);
	bool				CanRedo(void);
	void				ShowDialog(ELogicimDialog eDialog);
	void				PostDialog(ELogicimDialog eDialog);
	void				ShowPendingDialog(void);
	void				ImportAtStartup(void);
	void				Tick(int64 iUpdateTimeInMilliseconds);
	bool				ImportKicadSchematic(const char* szFilename, bool bCancel = false);
	bool				CanConvertAgain(void);
	bool				ConvertAgain(void);
	bool				ConvertFolder(const char* szFolder);
	void				CheckForFaults(void);
	bool				CheckFolder(const char* szFolder, const char* szFilename);
	bool				MarkFault(EFaultMark eMark, const char* szText);
	Ptr<CLogicimTestPane>	GetTestPane(void) const;
	bool				TickTest(void);
	bool				RunFolderTests(const char* szFolder, const char* szFilename);
	bool				SaveLayout(void);
	void				AddKeyContexts(CComponentInput* pcInput);
	void				ReadKeymap(void);
	bool				ApplyKeymapEdits(const char* szEdits);
	bool				ApplyChooserEdits(const char* szEdits);
	void				ResetLayout(void);
	void				SwitchPower(void);
	void				PowerUpZero(void);
	void				PowerUpRandom(void);
	void				PowerUpHalfSupply(void);
	void				NextPowerUpSeed(void);
	bool				IsPowerUpZero(void);
	bool				IsPowerUpRandom(void);
	bool				IsPowerUpHalfSupply(void);
	Ptr<CDockManager>	GetDock(void) const;
	bool				PaneClosing(CDockPane* pcPane) override;
	void				PaneClosed(CDockPane* pcPane) override;
	void				ActivePaneChanged(CDockPane* pcPane) override;
	void				DocumentSelected(CDockPane* pcPane) override;
	void				OpenInNewTab(SCircuitPlace* psPlace);
	void				ProjectChanged(void) override;
	bool				IsUndoShown(bool bRedo) override;
	bool				ShowUndo(bool bRedo) override;
	bool				DoUndo(bool bRedo) override;
	void				AppendUndoWhere(bool bRedo, CChars* pszDest) override;
	const char*				GetMessage(void);
	void				ActivateCanvas(CCircuitCanvas* pcCanvas);
	size				NumTabs(void);
	size				GetActiveTab(void) const;
	Ptr<CDockPane>		GetTabPane(size uiTab);
	void				GetTabPlace(size uiTab, SCircuitPlace* psDest);
	bool				ImportChosenKicadSchematic(const char* szFilename, bool bCancel = false);
	bool				NewProject(void);
	bool				LoadProject(const char* szFilename);
	bool				SaveProject(const char* szFilename, bool bOverwrite = false);
	const char*			GetProjectDialogStart(bool bSave);
	void				SetStartupImport(const char* szFilename);
	Ptr<CWindowTheme>	GetTheme(void) const;
	CLogicimSettings*	GetSettings(void);
	CLogicimCircuit*	GetLogicimCircuit(void);
	Ptr<CMenuContainer>	GetRecentMenu(void) const;
	Ptr<CMenuBar>	GetMenuBar(void) const;
	float32			GetZoom(void);
	void				SubcircuitSelected(void);
	void				EnterSubcircuit(CComponentView* pcInstance);
	void				LeaveSubcircuit(void);
	void				PrepareCanvasMenu(SFloat64Vec2 sGrid);
	Ptr<CMenuContainer>	GetCanvasMenu(void) const;
	void				CanvasMenuItemClicked(CMenuItem* pcItem);
	void				ReadSettings(void);
	bool				OpenRecentProject(size uiIndex);
	void				ClearRecentProjects(void);
	void				GetPlace(SCircuitPlace* psDest);
	bool				ShowPlace(SCircuitPlace* psPlace);
	bool				GoBack(void);
	void				SearchGoTo(size uiTab, const char* szPattern, CGoToItems* pcDest);
	SLogicimGoToTarget*	GetGoToTarget(SGoToItem* psItem);
	bool				GoToTarget(SLogicimGoToTarget* psTarget);
	bool				CanGoBack(void);
	bool				CanGoForward(void);
	CLogicimNavigationHistory*	GetHistory(void);
	Ptr<CTreeContainer>	GetSimulationTree(void) const;
	Ptr<CTreeContainer>	GetSubcircuitTree(void) const;
	Ptr<CTreeContainer>	GetFaultTree(void) const;
	bool				ActivateSimulationNode(const char* szPath);
	void				ListSubcircuits(void);
	void				FollowSubcircuitCommands(void);
	bool				FollowSubcircuitCommand(CCircuitView* pcCircuit);
	bool				KeepSubcircuitKeys(void);
	void				PlaceSubcircuitCommand(CCommand* pcCommand);
	bool				RenameSubcircuit(const char* szKey, const char* szNewTypeName, CChars* pszReason);
	bool				GetRenameTarget(ELogicimRenameFrom eFrom, CChars* pszDest);
	void				SetSubcircuitMenuNode(int32 iNode);
	bool				FocusPart(const char* szPart);
	bool				NewSubcircuit(const char* szName, CChars* pszReason);
	bool				AddSubcircuitFromFile(const char* szFilename, CChars* pszReason);
	bool				MoveSubcircuitToFile(const char* szKey, const char* szFilename, CChars* pszReason);
	bool				RemoveInclude(const char* szKey);
	void				DocumentMenuCreated(Ptr<CMenuContainer> pMenu) override;

protected:
	Ptr<CFont>				GenerateFont(const char* szFontFilename, const char* szName, float32 fPixelSize, EColourOrder eOrder);
	bool					LoadIcons(const char* szIconDirectory);
	Ptr<CImageCel>			ReadIcon(const char* szIconDirectory, const char* szIcon);
	void					CreateLooks(void);

	Ptr<CComponent>			CreateMenuBar(void);
	Ptr<CMenuContainer>		CreateMenu(const char* szText, ELogicimAction* aeActions, int iNumActions);
	void					AddMenuActions(Ptr<CMenuContainer> pMenu, ELogicimAction* aeActions, int iNumActions);
	Ptr<CMenuContainer>		CreateFileMenu(const char* szText);
	void					ShowRecentMenu(void);
	void					RecentItemClicked(CMenuItem* pcItem);
	void					OpenQueuedRecentProject(void);
	void					QueueClearRecentProjects(void);
	Ptr<CToolbar>			CreateToolbar(void);
	Ptr<CToolbar>			CreateToolStrip(ELogicimAction* aeActions, int iNumActions, bool bVertical);
	Ptr<CComponent>			CreateEditor(void);
	Ptr<CComponent>			CreateToolWindow(Ptr<CListContainer> pList);
	Ptr<CMenuContainer>		CreateViewMenu(const char* szText);
	void					ShowToolWindow(const char* szPaneID);
	void					RequestSettings(void);
	void					ShowSettingsDialog(void);
	Ptr<CKeymapPage>		CreateKeymapPage(Ptr<CSettingsDialog> pDialog);
	void					KeepKeymap(void);
	void					ShowSubcircuits(void);
	void					ShowSimulationTree(void);
	bool					Go(bool bBack);
	Ptr<CDockPane>			CreateTab(SCircuitPlace* psPlace);
	size					FindTab(CDockPane* pcPane);
	void					SwitchToTab(size uiTab);
	void					MakeTabActive(size uiTab);
	void					ShowTabPlace(size uiTab);
	void					NewTab(void);
	void					StoreTabs(void);
	void					RestoreTabs(void);
	void					CloseExtraTabs(void);
	void					UpdateTabTitles(void);
	void					FollowTabPlaces(void);
	void					AppendTabTitle(SCircuitPlace* psPlace, CChars* pszDest);
	void					SimulationTreeMenuAction(SComponentInputEvent* psEvent);
	void					SubcircuitTreeMenuAction(SComponentInputEvent* psEvent);
	void					TreeMenuItemClicked(CMenuItem* pcItem);
	void					OpenInstanceInNewTab(CComponentView* pcInstance);
	void					RecordLeft(SCircuitPlace* psLeft);
	void					NavigateBack(void);
	void					NavigateForward(void);
	void					RequestGoTo(void);
	void					ShowGoToDialog(void);
	void					CentreOnSelection(void);
	void					PressUndo(bool bRedo, bool bStep);
	Ptr<CTreeContainer>		CreateTree(void);
	void					ListSimulation(void);
	void					AddInstanceNodes(int32 iParent, CCircuitView* pcCircuit, const char* szPath);
	void					AppendInstanceShape(CChars* pszDest, CCircuitView* pcCircuit);
	int32					AddCircuitNodes(int32 iParent, size uiCircuit, CChars* pszShape, bool bNodes);
	const char*				GetEditedCircuitName(void);
	void					SimulationNodeActivated(void);
	Ptr<CStatusBar>			CreateStatusBar(void);

	Ptr<CCanvas>			CreateLine(int32 iWidth, int32 iHeight, ARGB32 sColour);
	Ptr<CLabel>				AddStatusField(Ptr<CStatusBar> pBar, int32 iWidth);

	void					AddCommands(void);
	void					AddPlaceCommands(void);
	void					AddCircuitKeys(void);
	void					ActionCommand(CCommand* pcCommand);
	void					PlaceCommand(CCommand* pcCommand);
	void					Move(void);
	void					PlaceComponent(const char* szName, bool bSubcircuit);
	void					DoAction(ELogicimAction eAction);
	void					UpdateInfo(void);
	void					ShowPropertiesDialog(void);
	int						AddPropertyEditor(CComponentProperties* pcProperties, SComponentProperty* psProperty, CArray<CTextField>* paTextFields, CArray<CCheckBox>* paCheckBoxes, CArray<CComboBox>* paComboBoxes);
	void					ShowNewSubcircuitDialog(void);
	void					RenameFocussedSubcircuit(void);
	void					RenameMenuSubcircuit(void);
	void					RenameTabSubcircuit(void);
	bool					CanRenameFocussedSubcircuit(void);
	bool					CanRenameMenuSubcircuit(void);
	bool					CanRenameTabSubcircuit(void);
	void					QueueRenameSubcircuit(ELogicimRenameFrom eFrom);
	void					ShowRenameSubcircuitDialog(void);
	bool					ApproveRenameSubcircuit(void);
	void					RemoveFocussedInclude(void);
	void					RemoveMenuInclude(void);
	void					RemoveTabInclude(void);
	void					RemoveTargetInclude(ELogicimRenameFrom eFrom);
	bool					CanRemoveFocussedInclude(void);
	bool					CanRemoveMenuInclude(void);
	bool					CanRemoveTabInclude(void);
	bool					CanRemoveInclude(ELogicimRenameFrom eFrom);
	void					MoveFocussedSubcircuit(void);
	void					MoveMenuSubcircuit(void);
	void					MoveTabSubcircuit(void);
	void					QueueMoveSubcircuit(ELogicimRenameFrom eFrom);
	bool					CanMoveFocussedSubcircuit(void);
	bool					CanMoveMenuSubcircuit(void);
	bool					CanMoveTabSubcircuit(void);
	bool					CanMoveSubcircuit(ELogicimRenameFrom eFrom);
	CCircuitView*			GetTargetCircuit(ELogicimRenameFrom eFrom);
	void					ShowMoveSubcircuitDialog(void);
	void					ShowAddSubcircuitFromFileDialog(void);
	void					ChooseSubcircuitFile(const char* szTitle, bool bSave, const char* szStart, CChars* pszChosen);
	void					RecordCircuitNames(void);
	void					FollowRenamedCircuit(void);
	void					RenamePlaces(const char* szKey, const char* szNewKey);
	void					SubcircuitMenuItemClicked(CMenuItem* pcItem);
	bool					CanCheckForFaults(void);
	void					FollowProjectFaults(void);
	void					ListFaults(void);
	void					ListFaultTexts(const char* szTitle, CArrayChars* paszTexts);
	void					ListFault(int32 iBoard, size uiFault);
	int64					GetFaultNodeData(size uiFault, size uiPlace);
	void					FaultSelected(void);
	void					AddFaultMarkItems(Ptr<CMenuContainer> pMenu);
	void					FaultTreeMenuAction(SComponentInputEvent* psEvent);
	bool					GetSelectedFault(SFaultMark* psMark, SProjectFile** ppsFile);
	bool					GetSelectedMark(EFaultMark* peMark);
	bool					CanMarkFault(void);
	bool					CanRemoveFaultMark(void);
	void					MarkFaultRecorded(void);
	void					MarkNotAFault(void);
	void					RemoveFaultMark(void);
	void					ShowMarkFaultDialog(void);
	bool					ApproveMarkFault(void);
	void					ShowFaults(void);
	void					RequestCheckFolder(void);
	void					ShowCheckFolderDialog(void);
	bool					ChooseFolderAndReport(const char* szTitle, const char* szReportTitle, const char* szReport, SFileChooserType* asTypes, size uiTypes, CChars* pszFolder, CChars* pszFilename);
	void					TellResult(const char* szTitle, const char* szText);
	void					AddTestCommands(void);
	void					AddTestMenu(void);
	void					ShowTests(void);
	void					RequestNewTest(void);
	void					RequestRenameTest(void);
	void					RequestAddColumn(void);
	void					RequestChangeColumn(void);
	void					RequestRunFolderTests(void);
	void					RequestBrowseTestPart(void);
	void					ShowTestNameDialog(bool bNew);
	void					AddTestReason(void);
	bool					ApproveTest(void);
	void					ShowTestColumnDialog(bool bNew);
	void					ShowRunFolderTestsDialog(void);
	void					ShowBrowseTestPartDialog(void);
	void					FolderTestsTick(void);
	void					ShowMessage(const char* szTitle, const char* szMessage, const char* szItems = NULL);
	void					ShowNewSimulationDialog(void);
	void					ShowSelectZoomDialog(void);
	void					ShowZoom(void);
	bool					ShowProjectDialog(bool bSave);
	bool					AskToSaveProject(void);
	bool					AskToOverwriteFiles(bool* pbOverwrite);
	bool					SaveProjectAsking(const char* szFilename);
	void					ShowLoadMessages(void);
	void					UpdateWindowTitle(void);
	bool					RequestExit(void);
	void					AskToSaveAndExit(void);
	void					ShowImportKicadDialog(void);
	void					ShowConvertFolderDialog(void);
	bool					WaitForImport(const char* szTitle, bool bBegun, bool bCancel = false);
	bool					ShowImportProgressDialog(const char* szTitle);
	void					ShowImportFaults(const char* szTitle);
	void					ShowKicadChanges(void);
	void					ShowImportProgress(void);
	void					ImportTick(void);
	void					ShowComponentChooser(void);
};


CCircuitView*	GetInstanceCircuit(CComponentView* pcComponent);
bool			IsCircuitUsed(CCircuitViews* pcCircuits, CCircuitView* pcCircuit);
int32			GetTreeNodeAt(Ptr<CTreeContainer> pTree, SComponentInputEvent* psEvent);
Ptr<CCommand>	FindLogicimPlaceCommand(CCommandSet* pcCommands, const char* szName, bool bSubcircuit);
void			ReadPlaceKeys(const char* szText, CCommandKeyList* pcKeys);
void			WritePlaceKeys(CCommandKeyList* pcKeys, CChars* pszText);


#endif // __LOGICIM_WINDOW_CONTENT_H__

