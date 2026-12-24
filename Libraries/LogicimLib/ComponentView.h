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
#ifndef __COMPONENT_VIEW_H__
#define __COMPONENT_VIEW_H__
#include "BaseLib/Constructable.h"
#include "BaseLib/Chars.h"
#include "BaseLib/Int32Vec2.h"
#include "BaseLib/Float64Vec2.h"
#include "BaseLib/XMLWriter.h"
#include "BaseLib/MarkupTag.h"
#include "MicroprocessorLib/CircuitComponent.h"
#include "Rotation.h"
#include "ComponentShapes.h"
#include "PortView.h"
#include "ComponentProperties.h"
#include "CircuitPainter.h"
#include "ViewPath.h"
#include "CircuitTest.h"


//The zoom GetImportBoundingBox paints at to measure.
#define COMPONENT_IMPORT_BOX_ZOOM	2.0


class CCircuitComponent;
class CCircuitViewport;
class CCircuitView;
class CCircuitFonts;
class CSubcircuitSimulation;
class CFamilyVoltageConfigurationStore;
class CComponentStateXML;
class CIntegratedCircuitView;
class CComponentView;
class CPlugView;


//The component a view made in one circuit simulation of one view path, and the supplies made to power it implicitly
//(see PowerPortsImplicitly), which go with it.
struct SViewPathComponent
{
	CViewPath*					pcViewPath;
	CCircuitSimulation*			pcCircuitSimulation;
	CCircuitComponent*			pcComponent;
	CArrayCircuitComponentPtr	apcSupplies;
};


typedef CArrayTemplate<SViewPathComponent>	CArrayViewPathComponent;


//Two port bits a component joins onto one trace, as a splitter joins a bit of its bus to a bit of one of its ends.
struct SPortBitJoin
{
	CPortView*	pcFrom;
	size		uiFromBit;
	CPortView*	pcTo;
	size		uiToBit;
};


typedef CArrayTemplate<SPortBitJoin>	CArrayPortBitJoin;


//How a component is drawn and where its ports are, as Logicim's ComponentView.  A view is drawn facing East about its
//position, as it's normally read (-y up and -x left), mirrored top to bottom if it's mirrored and turned by its
//rotation (see TransformPoint).  A view is made unmirrored; mirroring is set after it's made (SetMirrored), as the
//circuit does when loading it (LoadXMLAfterInit, which loads what every view of a kind has after LoadXML's Init).  As Logicim's views, it makes a component for each circuit simulation of
//each view path its circuit is on (CreateComponent), in the subcircuit simulation the path has for that circuit
//simulation, and remembers each by its path and circuit simulation.  A circuit used in many places, or simulated many
//times, has one set of views and a component of each per use.
//
//A view saves itself as an XML element named by GetXMLName with its properties as attributes.  LoadXML is called on a
//view that has been allocated but not initialised: it reads the attributes and initialises the view from them.  If it
//fails the view is left uninitialised and is freed without Kill.
//
//The bounding box is the shapes and ports, never text, so a component's size doesn't depend on the font it is drawn
//with (Logicim measured its labels into the box).  A component Logicim sized to its text (a constant's box is as long
//as its widest value) is sized by measuring the text when it's made, and its box is saved with it and loaded back,
//so a loaded circuit keeps its layout whatever fonts it's drawn in (see SaveXMLBox).
//
//A view that makes no component (a label or a tunnel) says so with MakesComponent.  A view with a connection name
//(a tunnel) joins its port views to those of every view with the same name.  A view can join bits of its port views
//onto the same traces (GetBitJoins), as a splitter does.  An instance of a subcircuit is a circuit instance view
//(GetCircuitInstanceView) too: the views of its subcircuit are on the path through it.  A plug (GetPlugView) joins the
//connectors of two of them.
//
//Some parts are for a person: a switch is worked and a display is read.  NumPanelBits says how many contacts or segments
//such a view has, 0 for any other, IsPanelInput which of the two it is, and GetPanel and SetPanel are their values.
//Design page: Docs/logicim/design.md
class CComponentView : public CConstructable
{
CONSTRUCTABLE(CComponentView);
protected:
	SInt32Vec2				msPosition;
	ERotation				meRotation;
	bool					mbMirrored;
	CChars					mszName;
	CChars					mszSchematicSymbol;  //What it was converted from, by its symbol's id in the schematic; empty for nothing.
	CChars					mszSchematicPins;  //Its ports' pins there, "1OE=1,1A=2": each port by its name and its pin's number.
	CComponentShapes		mcShapes;
	CArrayPortViewPtr		mapcPortViews;
	CArrayPortViewPtr		mapcHiddenPortViews;  //Joined by name only, see CPortView::SetHidden.
	SFloat64Bounds			msBounds;
	CArrayViewPathComponent	masComponents;

public:
			void					Init(int32 x, int32 y, ERotation eRotation, const char* szName);
	virtual void					Kill(void);

	virtual const char*				GetType(void) =0;
	virtual void					AppendPartName(CChars* pszDest);
	virtual CCircuitComponent*		CreateComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation, CFamilyVoltageConfigurationStore* pcFamilies) =0;
	virtual bool					MakesComponent(void);
	virtual const char*				GetConnectionName(void) const;
	virtual void					GetBitJoins(CArrayPortBitJoin* pasJoins);
	virtual CCircuitInstanceView*	GetCircuitInstanceView(void);
	virtual CIntegratedCircuitView*	GetIntegratedCircuitView(void);
	//noinspection BaseKnowsDerived: as GetCircuitInstanceView, for the wiring, the editor and the painting, which each want something else of it.
	virtual CPlugView*				GetPlugView(void);
	virtual CComponentView*			NewNextUnit(void);
	virtual void					Paint(CCircuitPainter* pcPainter);

	virtual const char*				GetXMLName(void) const =0;
	virtual bool					LoadXML(CMarkupTag* pcTag) =0;
	virtual void					GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext);
	virtual bool					InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext);
	virtual bool					InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts);
			void					SaveXML(CXMLWriter* pcWriter);
			bool					LoadXMLMirrored(CMarkupTag* pcTag);
	virtual bool					LoadXMLAfterInit(CMarkupTag* pcTag);
	virtual void					InitAfterProperties(CComponentProperties* pcProperties);
	virtual void					CopySchematicSymbol(CComponentView* pcFrom);
	virtual void					ChangeFilePaths(const char* szDirectory, bool bRelative);
	virtual ECircuitTestChange		GetTestChange(void);
	virtual bool					ChangeForTest(CCircuitComponent* pcComponent, SCircuitTestPart* psPart, CChars* pszReason);
	virtual CComponentStateXML*		GetComponentStateXML(void) const;

	virtual size					NumPanelBits(void);
	virtual bool					IsPanelInput(void);
	virtual uint64					GetPanel(CCircuitComponent* pcComponent, int64 iTime);
	virtual void					SetPanel(CTimeline* pcTimeline, CCircuitComponent* pcComponent, uint64 uiValue);
	virtual size					GetPanelBitAt(SFloat64Vec2 sGrid);

			void					DisconnectComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation);
			void					DestroyComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation);
			CCircuitComponent*		GetComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation);
			CCircuitComponent*		GetComponent(CCircuitPainter* pcPainter);
			size					NumComponents(void) const;

			void					SetPosition(int32 x, int32 y);
			SInt32Vec2				GetPosition(void) const;
			void					SetRotation(ERotation eRotation);
			ERotation				GetRotation(void) const;
			void					SetMirrored(bool bMirrored);
			bool					IsMirrored(void) const;
			const char*				GetName(void) const;
			void					SetSchematicSymbol(const char* szSymbol);
			const char*				GetSchematicSymbol(void) const;
			void					AddSchematicPin(const char* szPortName, const char* szNumber);
			bool					GetSchematicPin(const char* szPortName, CChars* pszNumber);
			bool					GetSchematicPort(const char* szNumber, CChars* pszPortName);
	static	bool					FindPortText(const char* szPorts, const char* szPortName, CChars* pszText);
			CComponentShapes*		GetShapes(void);

			CPortView*				AddPortView(const char* szPortName, int32 x, int32 y);
			CPortView*				AddPortView(CArrayChars* paszPortNames, int32 x, int32 y);
			size					NumPortViews(void) const;
			CPortView*				GetPortView(size uiIndex);
			CPortView*				AddHiddenPortView(const char* szPortName, const char* szConnectionName);
			size					NumHiddenPortViews(void) const;
			CPortView*				GetHiddenPortView(size uiIndex);
			CPortView*				GetPortView(const char* szPortName);

			void					CalculateBounds(void);
			bool					GetLocalBounds(SFloat64Bounds* psBox);
			bool					GetBoundingBox(SFloat64Bounds* psBox);
			bool					GetImportBoundingBox(CCircuitFonts* pcFonts, SFloat64Bounds* psBox);

protected:
			CSubcircuitSimulation*	CanCreateComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation);
			bool					PostCreateComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation, CCircuitComponent* pcComponent, CArrayCircuitComponentPtr* papcSupplies = NULL);
			SViewPathComponent*		FindComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation, size* puiIndex);
	virtual	void					SaveXMLAttributes(CXMLWriter* pcWriter);
	virtual	void					SaveXMLElements(CXMLWriter* pcWriter);
	static	bool					LoadXMLPlacement(CMarkupTag* pcTag, int32* px, int32* py, ERotation* peRotation, char** pszName);
	static	void					SaveXMLBox(CXMLWriter* pcWriter, SInt32Bounds* psBox);
	static	bool					LoadXMLBox(CMarkupTag* pcTag, SInt32Bounds* psBox);
	static	void					SaveXMLBox(CXMLWriter* pcWriter, SFloat64Bounds* psBox);
	static	bool					LoadXMLBox(CMarkupTag* pcTag, SFloat64Bounds* psBox);
	virtual	void					IncludeExtraBounds(SFloat64Bounds* psBounds);
	static	void					IncludePixelBounds(CCircuitViewport* pcViewport, CInt32Rect* pcPixels, SFloat64Bounds* psBounds);
			void					PaintShapes(CCircuitPainter* pcPainter);
			void					PaintPorts(CCircuitPainter* pcPainter);
};


typedef CArrayTemplatePtr<CComponentView>	CArrayComponentViewPtr;


void DestroySimulatedComponent(CCircuitComponent* pcComponent, CCircuitSimulation* pcCircuitSimulation);


#endif // __COMPONENT_VIEW_H__
