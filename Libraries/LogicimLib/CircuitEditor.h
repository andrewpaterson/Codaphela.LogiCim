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
#ifndef __CIRCUIT_EDITOR_H__
#define __CIRCUIT_EDITOR_H__
#include "CircuitPlace.h"
#include "InstancePath.h"
#include "CircuitViews.h"
#include "CircuitFonts.h"
#include "CircuitSelection.h"
#include "CircuitEdit.h"
#include "BaseLib/UndoStack.h"


class CCircuitSimulation;
class CFamilyVoltageConfigurationStore;
class CWirePullEdit;
class CMoveComponentsEdit;
class CXMLWriter;
class CMarkupTag;
class CTraceAutoConnector;
class CCircuitTestRun;


//The wires from a port of a component being moved to the next junction or port, and where they end: a port of a
//component that isn't moving (pcTargetPort) or a junction of the rest of the net (pcTargetPort is then a port of the
//net, NULL if it has none).  pcNetPort names the net the lead ends on, the same port for every lead ending on it, so
//leads to one net are routed as one net (see CCircuitEditor::RouteLeads).
struct SMoveLead
{
	CPortView*			pcPort;
	SInt32Vec2			sTarget;
	CPortView*			pcTargetPort;
	CPortView*			pcNetPort;
	CArrayTraceViewPtr	apcTraces;
};


typedef CArrayTemplate<SMoveLead>	CArrayMoveLead;


//A lead's wire taken out of the circuit (see CCircuitEditor::LiftLeads) and where it was in the circuit's wires.
struct SLiftedLead
{
	CTraceView*	pcTrace;
	size		uiIndex;
};


typedef CArrayTemplate<SLiftedLead>	CArrayLiftedLead;


//An end of a wire being moved that was joined to something that isn't moving (a wire or a port), and where it was.
//While the wire moves it's joined back there by a stretch of new wire, see CCircuitEditor::GetAnchorLines.
struct SMoveAnchor
{
	CTraceView*		pcTrace;
	bool			bStart;
	SInt32Vec2		sOriginal;
};


typedef CArrayTemplate<SMoveAnchor>	CArrayMoveAnchor;


//An included file as Save wrote it: hashes of its bytes and of the circuits in it (see SProjectFile).
struct SWrittenFile
{
	uint64	uiContents;
	uint64	uiCircuits;
};


typedef CArrayTemplate<SWrittenFile>	CArrayWrittenFile;


//Where the wires followed out from a moved port or wire end go (see CCircuitEditor::FollowChain).
enum EMoveChain
{
	MC_None,
	MC_Follows,
	MC_Stops,
};


//The ways the editor turns or flips components (see CCircuitEditor::TransformComponents).
enum EEditTransform
{
	ET_RotateRight,
	ET_RotateLeft,
	ET_FlipHorizontally,
	ET_FlipVertically,
};


//Edits a project's circuits while one of them is simulated, as Logicim's editor (Logicim, CircuitEditor and
//SubcircuitEditor): selecting, placing, moving, turning and deleting components and wires, drawing wires, and loading
//and saving.  The editor owns the circuits and the simulation; the families and fonts are the caller's.
//
//The pointer is given in grid space.  Button one's press starts an edit (or ends a placement): on a selected view it
//moves the selection if dragged; on a hovered connection it pulls a wire out if dragged (see CWirePullEdit); on a
//component that isn't selected, without shift, it selects just that component and moves it if dragged; anywhere else
//it drags a selection rectangle; its release ends the edit.  The selection mode follows the control and shift keys
//(see SetModifiers and CalculateSelectionMode).
//
//With no edit and nothing selected the component under the pointer is hovered, and a connection (a port or a wire's
//end) on the grid point under the pointer in it, or else a point on a wire there, as Logicim's
//calculateHighlightedPort.  Turning acts on the hovered component.  Deleting a hovered point on a wire deletes the
//wire; a hovered connection, the wires ending there or else the component.
//
//A wire pulled from one component's port and released on another's is routed around the components (see
//CTraceAutoConnector) rather than drawn as pulled, which Logicim doesn't do.
//
//A drag moves views in one of two ways.  Dragged with button one alone they're detached: they come off their wires
//(which stay where they were) and move on their own, drawn as disconnected, and when dropped they join whatever their
//ports and wires land on.  The simulations are rewired with them detached when the move starts (see
//CCircuitWiring::SetDetached), so their components keep their state.
//
//Dragged with control held, or turned or flipped from the keyboard, they stay connected, which Logicim doesn't do.
//When the move starts the wires that aren't moving are followed out from each moved port and each end of each moved
//wire (see FollowChain).  Wires that end on nothing, or on something else that's moving, move with the views.  Wires
//from a port that end on a junction or a port that isn't moving (its lead; none if the port is right on one) are taken
//out once the views move, and the port routed again to where its lead went (see CTraceAutoConnector) each time they
//move, or wired there straight if there's no route; the routes are drawn as disconnected wires until the move is done.
//Each end of a moved wire still joined to something that isn't moving is joined back to where it was by new wire,
//along and then across, drawn as a disconnected wire while it moves and added when the move is done.  The simulations
//aren't rewired until then; a move that ends where it started puts the leads back.
//
//A move can also be started without a drag (see StartMove): the selection, or else the component under the pointer,
//follows the pointer with the button up, as a placement does, until a press drops it.  It's detached, or connected if
//control is held when it starts.
//
//Wires are kept as Logicim keeps them (see MergeTraceLines): those along each other are merged and they're split
//where one ends on another and at ports, whenever wires are drawn, moved or deleted, or components moved.
//
//The simulation runs on unchanged while views are edited.  Placed components are made in every simulation of every
//path through the circuit being edited, and started; deleted ones are taken out of them; and after any change each
//simulation is rewired (see CCircuitWiring::Rewire), so components that didn't move keep their state.  A simulation
//shouldn't run while an edit is in progress (CanRun).
//
//A component's properties (see CComponentProperties) are edited as Logicim's property editor dialog edits them: the
//hovered component's, or else the selected one's, are listed by GetProperties and a new component made from them (and
//turned to a rotation and mirrored or not) replaces it, in the circuit and in the running simulations, by SetProperties.
//
//A saved project is a circuits file (see CircuitFile.h) with an <Editor> element naming the circuit being edited, the
//rotation new components are placed with (and mirrored, only when they are) and the selection in it (each <Selected> a
//component's or wire's index).
//
//Turning and flipping act on what's being moved or placed, or else the component under the pointer, or else the
//selection, about the pointer.  Components placed afterwards are turned and flipped too.  Flipping horizontally mirrors
//left to right on the screen and vertically top to bottom, whichever way the components face.
//
//Undo and redo are Logicim's: after each change (and a load) the whole project is saved onto an undo stack (see
//CUndoStack), and undoing or redoing loads one of those again, simulation and all.  A change that only changed the
//selection is marked so: Undo and Redo skip it, as if it were part of the change before or after it, and stepping (as
//Logicim does) doesn't.  Moving (to another circuit, into or out of an instance) isn't a change: each snapshot is where
//its change was made, and undoing a change goes back there (GetUndoPlace says where, for an application to show it
//first).
//
//A project's circuits can be in other files than its own (see CCircuitViews), whose main circuits are its subcircuits:
//IncludeFile adds one, a change.  Circuits are named by their keys (CCircuitView::GetKey) wherever one is named here
//and in places.  A circuit made with NewCircuit is in the file of the circuit edited.  Changing a circuit of an included
//file changes it everywhere it is used, and Save writes the project's file and each included one whose circuits aren't
//as the file has them (GetChangedFiles).  One that something else has written since it was read is only written if
//Save is told to.  What has been written is kept (masWritten) so that undoing past a save is seen as a change again.
//
//When a project is loaded, an instance whose included subcircuit has changed since is laid out again, its wires routed
//to where its pins are now; one from a pin that has gone stays where it was, and the circuits' messages say so (see
//LayOutChangedInstances).  A simulation saved with the project is then no longer of its circuits, and starts afresh.
//
//Renaming a circuit (RenameCircuit) is a change: its instances take the new name and are laid out again for it, their
//wires routed to where their pins are now, as a move routes a moved component's (see LayOutRenamedInstances).  The
//simulation keeps running.
//
//A test of a circuit (see SCircuitTest) runs on a simulation made for it (StartTest), which stays as the test leaves it,
//with the test's drivers on the circuit's pins, so that the circuit can be looked into and run on.  The editor owns the
//run.  It ends when the simulation does, and at any change to a circuit or a test, as its results are then of what was.
//Meanwhile what is saved, and undo's snapshots, are without the simulation.
//
//What's told when the project changes: after each change saved for undo (an edit, a change of selection) and after an
//undo or redo, so an application's views of the circuits can follow them.
class CCircuitEditorListener
{
public:
	virtual void	ProjectChanged(void) = 0;
};


//The editor is an object; keep it under the root.  It holds its simulation and fonts.
class CCircuitEditor : public CObject
{
CONSTRUCTABLE(CCircuitEditor);
DESTRUCTABLE(CCircuitEditor);
protected:
	CCircuitViews*						mpcCircuits;
	CCircuitView*						mpcCircuit;  //The circuit edited: the simulated one, or the one inside the instance entered.
	CViewPath*							mpcViewPath;  //Into the instance entered (see EnterInstance), NULL at the top.
	Ptr<CCircuitSimulation>				mpSimulation;
	CCircuitTestRun*					mpcTestRun;  //On the simulation, NULL if no test is.
	CFamilyVoltageConfigurationStore*	mpcFamilies;
	Ptr<CCircuitFonts>					mpFonts;
	CCircuitSelection					mcSelection;
	CUndoStack							mcUndo;
	CArrayWrittenFile					masWritten;
	CArrayCircuitPlace					masTabs;  //An application's tabs, kept with the project (SetTabs).
	CCircuitEditorListener*				mpcListener;  //Not held, NULL for none.
	size								muiActiveTab;
	CCircuitEdit*						mpcEdit;
	CComponentView*						mpcNextUnit;
	ERotation							meCreationRotation;
	bool								mbCreationMirrored;
	CComponentView*						mpcHover;
	bool								mbHoverConnection;
	SInt32Vec2							msHoverConnection;
	CTraceView*							mpcHoverTrace;  //The wire the hovered connection is a point on, NULL if it's a connection.
	CArrayMoveLead						masLeads;  //Of the components being moved.
	CArrayTraceViewPtr					mapcFollowing;  //Wires that only hang off the components being moved, moving with them.
	CArrayMoveAnchor					masAnchors;  //Of the wires being moved.
	bool								mbDetachedMove;  //The views being moved are detached from their wires.
	bool								mbLeadsLifted;  //The leads' wires are out of the circuit, routed live.
	CArrayLiftedLead				masLiftedLeads;  //The leads' wires taken out, in the order they were in, owned by the editor until put back.
	CArrayTraceViewPtr					mapcLeadRoutes;  //The leads routed to where the moved ports are now, in the circuit.
	SFloat64Vec2						msPointer;
	bool								mbPointer;
	bool								mbControl;
	bool								mbShift;

public:
	void				Init(CFamilyVoltageConfigurationStore* pcFamilies, Ptr<CCircuitFonts> pFonts);
	void				Class(void) override;
	void				Free(void) override;

	CCircuitView*		AddCircuit(const char* szTypeName);
	bool				RenameCircuit(const char* szKey, const char* szNewTypeName);
	CCircuitView*		NewCircuit(const char* szTypeName);
	bool				Simulate(const char* szKey);
	void				SetPowerUp(EPowerUpState ePowerUpState, uint32 uiSeed);
	bool				SwitchPower(void);
	CComponentView*		GetSwitchAt(SFloat64Vec2 sPosition, size* puiContact, bool* pbClosed);
	bool				WorkSwitchAt(SFloat64Vec2 sPosition);

	void				ButtonPressed(SFloat64Vec2 sPosition);
	void				ButtonReleased(SFloat64Vec2 sPosition);
	void				PointerMoved(SFloat64Vec2 sPosition);
	void				SetModifiers(bool bControl, bool bShift);

	bool				StartPlaceComponent(const char* szXMLName);
	bool				StartPlaceSubcircuit(const char* szKey);
	bool				StartMove(void);
	void				RotateRight(void);
	void				RotateLeft(void);
	void				FlipHorizontally(void);
	void				FlipVertically(void);
	bool				Delete(void);
	void				StopEdit(void);

	CComponentView*		GetPropertiesComponent(void);
	void				GetProperties(CComponentView* pcComponent, CComponentProperties* pcProperties);
	CComponentView*		SetProperties(CComponentView* pcComponent, CComponentProperties* pcProperties, ERotation eRotation, bool bMirrored);

	bool				Save(const char* szFilename, bool bOverwrite = false);
	bool				Load(const char* szFilename);
	void				GetChangedFiles(CArrayProjectFilePtr* papsChanged, CArrayProjectFilePtr* papsOnDisk);
	CCircuitView*		IncludeFile(const char* szFilename, const char* szProjectFilename);
	CCircuitView*		MoveCircuitToFile(const char* szKey, const char* szFilename);
	bool				RemoveInclude(const char* szKey);
	void				SetFaultMark(SProjectFile* psFile, SFaultMark* psMark);
	void				SetTest(SProjectFile* psFile, SCircuitTest* psTest);
	void				RemoveTest(SProjectFile* psFile, const char* szName);
	bool				RenameTest(SProjectFile* psFile, const char* szName, const char* szNewName);
	bool				StartTest(SProjectFile* psFile, const char* szName);
	void				EndTest(void);
	CCircuitTestRun*	GetTestRun(void) const;
	bool				ReplaceFiles(CCircuitViews* pcConverted, CArrayProjectFilePtr* papsConverted, const char* szProjectFilename);
	void				SaveXML(CXMLWriter* pcWriter, const char* szFilename = NULL);
	bool				LoadXML(CMarkupTag* pcRoot, const char* szFilename);
	void				PushUndo(bool bSelectionOnly);
	bool				Undo(bool bStep = false);
	bool				Redo(bool bStep = false);
	bool				CanUndo(bool bStep = false);
	bool				CanRedo(bool bStep = false);
	bool				GetUndoPlace(bool bRedo, bool bStep, SCircuitPlace* psDest);
	void				EnterPlace(SCircuitPlace* psPlace);
	CUndoStack*			GetUndoStack(void);
	void				SetListener(CCircuitEditorListener* pcListener);
	void				SetTabs(CArrayCircuitPlace* pasTabs, size uiActive);
	CArrayCircuitPlace*	GetTabs(void);
	size				GetActiveTab(void) const;

	void				Paint(CCircuitPainter* pcPainter);

	bool				CanRun(void);
	bool				IsEditing(void) const;
	CCircuitViews*		GetCircuits(void) const;
	CCircuitView*		GetCircuit(void) const;
	CCircuitView*		GetTopCircuit(void) const;
	CViewPath*			GetViewPath(void) const;
	bool				IsInInstance(void) const;
	bool				EnterInstance(CComponentView* pcInstance);
	bool				LeaveInstance(void);
	bool				EnterInstancePath(const char* szPath);
	CViewPath*			GetInstanceViewPath(const char* szPath);
	void				GetInstancePathText(CChars* psz);
	void				LeaveInstances(void);
	CComponentView*		GetComponentAt(SFloat64Vec2 sPosition);
	void				SelectOnly(CComponentView* pcComponent);
	CCircuitSimulation*	GetSimulation(void);
	CCircuitFonts*		GetFonts(void);
	CCircuitSelection*	GetSelection(void);
	CComponentView*		GetHover(void) const;
	bool				GetHoverConnection(SInt32Vec2* psConnection);
	CTraceView*			GetHoverTrace(void) const;
	ERotation			GetCreationRotation(void) const;
	bool				IsCreationMirrored(void) const;
	bool				IsControl(void) const;
	bool				IsShift(void) const;

	CMoveComponentsEdit*	NewMoveEdit(bool bConnected);
	void				StartMoveViews(CArrayComponentViewPtr* papcComponents, CArrayTraceViewPtr* papcTraces, bool bNew, bool bConnected, CArrayTraceViewPtr* papcFollowing);
	void				MovedViews(void);
	void				DoneMoveViews(CArrayComponentViewPtr* papcComponents, CArrayTraceViewPtr* papcTraces, bool bSelect, bool bNew, bool bChanged);
	void				DeleteViews(CArrayComponentViewPtr* papcComponents, CArrayTraceViewPtr* papcTraces);
	bool				SelectInRectangle(SFloat64Vec2 sStart, SFloat64Vec2 sEnd, CCircuitSelection* pcPrevious);
	void				PullWire(CWirePullEdit* pcPull);

protected:
	CComponentView*		NewFromProperties(CComponentView* pcComponent, CComponentProperties* pcProperties, ERotation eRotation, bool bMirrored);
	void				FollowBoardName(const char* szOldName, CComponentView* pcBoard);
	void				DestroyInSimulations(CComponentView* pcComponent);
	void				CreateNewComponents(CArrayComponentViewPtr* papcComponents);
	void				TakeAnchorLines(bool bChanged, CArrayTraceLine* pasAnchorLines);
	void				EndLeads(bool bChanged, CArrayTraceViewPtr* papcSeeds);
	void				RewireMovedViews(CArrayComponentViewPtr* papcComponents, CArrayTraceViewPtr* papcTraces, CArrayTraceLine* pasAnchorLines, CArrayTraceViewPtr* papcSeeds, CArrayTraceViewPtr* papcAdded);
	void				KeepMovedTraces(CArrayTraceViewPtr* papcTraces, CArrayTraceViewPtr* papcAdded);
	void				GetMovedLines(CArrayTraceViewPtr* papcTraces, CArrayTraceLine* pasMovedLines);
	void				AddPortTraces(CArrayComponentViewPtr* papcComponents, CArrayTraceViewPtr* papcSeeds);
	void				ReplaceTouched(CArrayTraceViewPtr* papcTraces);
	void				SelectMoved(CArrayComponentViewPtr* papcComponents, CArrayTraceViewPtr* papcAdded, CArrayTraceLine* pasMovedLines);
	void				StartEdit(CStatefulEdit* pcEdit, SFloat64Vec2 sStart);
	void				DoneEdit(SFloat64Vec2 sPosition);
	void				DiscardEdit(void);
	void				KillEdit(void);
	bool				StartPlace(CComponentView* pcComponent);
	bool				StartMove(bool bConnected);
	void				TransformComponents(EEditTransform eTransform);
	void				UpdateHover(void);
	void				ClearHover(void);
	void				GetTracesEndingAt(SInt32Vec2 sPoint, CArrayTraceViewPtr* papcTraces);
	bool				RouteWire(SInt32Vec2 sFrom, SInt32Vec2 sTo);
	void				FollowFrom(SInt32Vec2 sPoint, CPortView* pcPort, CArrayComponentViewPtr* papcComponents, CArrayTraceViewPtr* papcMoving, CArrayTraceViewPtr* papcFollowing);
	void				LayOutRenamedInstances(CCircuitView* pcRenamed);
	bool				LayOutChangedInstances(CCircuitViews* pcCircuits);
	void				LayOutInstancesIn(CCircuitView* pcCircuit, CArrayComponentViewPtr* papcInstances);
	EMoveChain			FollowChain(SInt32Vec2 sPoint, CArrayComponentViewPtr* papcComponents, CArrayTraceViewPtr* papcMoving, CArrayTraceViewPtr* papcChain, SInt32Vec2* psEnd, CPortView** ppcPortAt);
	CTraceView*			FindStillTraceAt(SInt32Vec2 sPoint, CTraceView* pcFrom, CArrayTraceViewPtr* papcMoving, CArrayTraceViewPtr* papcChain, size* puiStill, size* puiMoving);
	CPortView*			FindNetPort(SInt32Vec2 sPoint, CArrayTraceViewPtr* papcExcluded, CArrayComponentViewPtr* papcComponents);
	void				LiftLeads(void);
	bool				IsLiftedLead(CTraceView* pcTrace);
	void				RouteLeads(void);
	void				AddLeadConnections(CTraceAutoConnector* pcConnector, CArrayTemplatePrimitive<size>* pauiConnections);
	void				AddStraightLead(SMoveLead* psLead);
	void				KillLeadRoutes(void);
	void				RestoreLeads(void);
	void				FinishLeads(CArrayTraceViewPtr* papcSeeds);
	void				KillLeads(void);
	void				InitPropertiesContext(SComponentPropertiesContext* psContext);
	void				FindAnchors(CArrayComponentViewPtr* papcComponents, CArrayTraceViewPtr* papcTraces);
	bool				IsJoinedAt(SInt32Vec2 sPoint, CArrayComponentViewPtr* papcComponents, CArrayTraceViewPtr* papcTraces);
	void				GetAnchorLines(SMoveAnchor* psAnchor, CArrayTraceLine* pasLines);
	void				PaintAnchors(CCircuitPainter* pcPainter);
	void				GetEditedPaths(CArrayViewPathPtr* papcViewPaths);
	void				CreateComponents(CArrayComponentViewPtr* papcComponents);
	bool				Rewire(CArrayComponentViewPtr* papcDetachedComponents = NULL, CArrayTraceViewPtr* papcDetachedTraces = NULL);
	void				UpdateInstancePins(void);
	void				KillProject(bool bFreeing = false);
	bool				LoadUndo(size uiIndex);
	void				SaveEditorXML(CXMLWriter* pcWriter, const char* szFilename);
	bool				LoadProjectXML(CMarkupTag* pcRoot, const char* szFilename, const char* szMovedKey, const char* szMovedFilename);
	void				SaveTabsXML(CXMLWriter* pcWriter, const char* szFilename);
	void				SaveCircuitKeyXML(CXMLWriter* pcWriter, const char* szKey, const char* szFilename);
	bool				IsFileChanged(SProjectFile* psFile, bool* pbOnDisk);
	void				TellProjectChanged(void);
	bool				ReadUndoPlace(size uiIndex, SCircuitPlace* psDest);
	void				KillSimulation(bool bFreeing = false);
};


#endif // __CIRCUIT_EDITOR_H__

