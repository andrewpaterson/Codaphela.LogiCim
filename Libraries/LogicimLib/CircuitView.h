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
#ifndef __CIRCUIT_VIEW_H__
#define __CIRCUIT_VIEW_H__
#include "BaseLib/ArrayInt.h"
#include "MicroprocessorLib/CircuitComponent.h"
#include "ComponentView.h"
#include "TraceView.h"
#include "TraceLines.h"
#include "ValueView.h"
#include "ProjectFile.h"


class CCircuitSimulation;
class CCircuit;
class CFamilyVoltageConfigurationStore;


//The components and wires of one circuit, as the views part of Logicim's SubcircuitView, named by its type name (a
//circuit on its own has none).  It owns its views.  CreateSimulation makes each component in a circuit simulation for
//a view path ending in this circuit, and those of the subcircuits in it for the paths through their instances, starts
//it, and then wires the ports the wires connect, live, as Logicim's editor does (see CCircuitWiring).  Without bStart
//it wires them without starting, for a saved simulation to be loaded into.  A circuit is the first view of its own top
//path (as Logicim's SubcircuitEditor); simulating its top path puts the circuit simulation's top simulation on the
//path.
//
//KillTraces is only for a circuit that isn't being simulated: the simulation's traces aren't rewired.
//
//A simulated circuit is edited live, as CCircuitEditor does: CreateComponents makes added views' components, and
//DestroyComponent takes removed views' components out of the running simulation, and then the simulation is wired
//again (see CCircuitWiring::Rewire).
//
//An instance of the circuit shows its pins on its sides in their order (their weights).  A side can instead have a
//fixed number of pin positions (SetPinPositions), as a board's edge connector does: then a pin's weight is its position
//along the side from 0, a position without a pin is left empty and the side is as long as all its positions.
//
//The keys that place an instance of the circuit are the project's, kept with it as the application writes them
//(SetPlaceKeys): LogiCim's are "<context>:<keys>" separated by semicolons.
//
//SaveXML writes a <Circuit> element (with a type attribute if it has a type name, leftPositions, rightPositions,
//topPositions and bottomPositions for the sides with fixed positions, and placeKeys if it has any) holding an element per component (in the order
//they were added) and then a <Trace> per wire.  LoadXML adds what such an element holds to the circuit
//view.  Instances of subcircuits in it are loaded without their subcircuits, which are found by type name afterwards
//(see CCircuitViews).
//
//In a project a circuit is in one of its files (GetFile), and its type name is only its own there: another file can
//have a circuit of the same name.  Its key (GetKey) is its own in the project: its type name if it's in the project's
//own file, otherwise the file's full path, CIRCUIT_KEY_SEPARATOR and its type name.
//
//SavePinsXML and LoadPinsXML are only a circuit's pins as they show on an instance of it, which an instance keeps of a
//subcircuit in another file (see CSubcircuitInstanceView).
//Design page: Docs/logicim/design.md
class CCircuitView : public CCircuitInstanceView
{
protected:
	CChars					mszTypeName;
	CArrayComponentViewPtr	mapcComponents;
	CArrayTraceViewPtr		mapcTraces;
	int32					maiPinPositions[4];  //Left, right, top and bottom: the side's fixed pin positions, 0 if its pins are in order.
	CChars					mszPlaceKeys;
	SProjectFile*			mpsFile;  //NULL for a circuit that isn't in a project.
	CChars					mszKey;

public:
	void				Init(void);
	void				Kill(void);

	CComponentView*		Add(CComponentView* pcComponent);
	CTraceView*			AddTrace(int32 iX0, int32 iY0, int32 iX1, int32 iY1);
	CTraceView*			AddTraces(int32 iX0, int32 iY0, int32 iX1, int32 iY1);
	bool				Remove(CComponentView* pcComponent);
	bool				Replace(CComponentView* pcOld, CComponentView* pcNew);
	bool				RemoveTrace(CTraceView* pcTrace);
	void				InsertTrace(CTraceView* pcTrace, size uiIndex);
	void				ReplaceWires(CArrayTraceLine* pasLines, CArrayTraceViewPtr* papcSeeds, CArrayTraceViewPtr* papcAdded);
	void				KillTraces(void);

	size				NumComponents(void) const;
	CComponentView*		GetComponent(size uiIndex);
	size				NumTraces(void) const;
	CTraceView*			GetTrace(size uiIndex);
	size				FindComponentIndex(CComponentView* pcComponent);
	CComponentView*		FindComponent(const char* szName);
	CComponentView*		FindInstance(const char* szName);
	size				FindTraceIndex(CTraceView* pcTrace);
	void				CollectPortViews(CArrayPortViewPtr* papcPortViews);
	void				CollectHiddenPortViews(CArrayPortViewPtr* papcPortViews);
	void				CollectTracesFrom(size uiFirst, CArrayTraceViewPtr* papcTraces);

	bool				CreateSimulation(CViewPath* pcViewPath, CCircuitSimulation* pcSimulation, CFamilyVoltageConfigurationStore* pcFamilies, bool bStart = true);
	void				DisconnectSimulation(CViewPath* pcViewPath, CCircuitSimulation* pcSimulation);
	bool				CreateComponents(CViewPath* pcViewPath, CCircuitSimulation* pcSimulation, CFamilyVoltageConfigurationStore* pcFamilies, CArrayComponentViewPtr* papcComponents, CArrayCircuitComponentPtr* papcCreated);
	void				DestroyComponent(CComponentView* pcComponent, CViewPath* pcViewPath, CCircuitSimulation* pcSimulation);
	void				CalculateJunctions(void);

	CCircuitView*		GetInstanceCircuitView(void);
	void				AppendDescription(CChars* psz);
	void				SetTypeName(const char* szTypeName);
	const char*			GetTypeName(void) const;
	void				SetFile(SProjectFile* psFile);
	SProjectFile*		GetFile(void) const;
	const char*			GetKey(void) const;
	void				SetPinPositions(EPinAlignment eSide, int32 iPositions);
	int32				GetPinPositions(EPinAlignment eSide);
	void				SetPlaceKeys(const char* szKeys);
	const char*			GetPlaceKeys(void) const;

	void				SaveXML(CXMLWriter* pcWriter);
	bool				LoadXML(CMarkupTag* pcCircuitTag);
	void				SavePinsXML(CXMLWriter* pcWriter);
	bool				LoadPinsXML(CMarkupTag* pcPinsTag);
	void				CopyPins(CCircuitView* pcSource);
	void				ChangeFilePaths(const char* szFilename, bool bRelative);

	void				Paint(CCircuitPainter* pcPainter);
	bool				GetBoundingBox(SFloat64Bounds* psBox);
	CComponentView*		GetComponentAt(SFloat64Vec2 sPosition);
	CTraceView*			GetTraceAt(SInt32Vec2 sPoint);
	bool				IsConnectionAt(SInt32Vec2 sPoint);
	CPortView*			GetPortViewAt(SInt32Vec2 sPoint);
	void				GetViewsInRectangle(SFloat64Vec2 sStart, SFloat64Vec2 sEnd, CArrayComponentViewPtr* papcComponents, CArrayTraceViewPtr* papcTraces);

protected:
	void				UpdateKey(void);
	void				DestroySimulation(CViewPath* pcViewPath, CCircuitSimulation* pcSimulation);
	void				AddTouchingTraces(STraceLine* psLine, CArrayTraceViewPtr* papcTraces);
	void				CollectReplacedTraces(CArrayTraceLine* pasLines, CArrayTraceViewPtr* papcSeeds, CArrayTraceViewPtr* papcReplaced);
	void				KillTracesToLines(CArrayTraceViewPtr* papcTraces, CArrayTraceLine* pasLines);
	void				CollectPortsOnLines(CArrayTraceLine* pasLines, CArrayInt32Vec2* pasPorts);
};


void	PaintCircuitGrid(CCircuitPainter* pcPainter);
int32	RoundToGrid(float64 f);
bool	GetViewsBoundingBox(CArrayComponentViewPtr* papcComponents, CArrayTraceViewPtr* papcTraces, SFloat64Bounds* psBox);


#endif // __CIRCUIT_VIEW_H__
