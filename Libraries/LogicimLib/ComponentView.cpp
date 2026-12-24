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
#include "BaseLib/ConstructorCall.h"
#include "BaseLib/PointerFunctions.h"
#include "BaseLib/StringHelper.h"
#include "BaseLib/Logger.h"
#include "MicroprocessorLib/CircuitComponent.h"
#include "MicroprocessorLib/CircuitSimulation.h"
#include "SupportLib/GeometryMap.h"
#include "SupportLib/SpriteMap.h"
#include "StandardLib/Objects.h"
#include "CircuitViewport.h"
#include "CircuitColours.h"
#include "ComponentView.h"


//////////////////////////////////////////////////////////////////////////
//
// Subclasses add their shapes and port views and then CalculateBounds.
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::Init(int32 x, int32 y, ERotation eRotation, const char* szName)
{
	msPosition.Init(x, y);
	meRotation = eRotation;
	mbMirrored = false;
	mszName.Init(szName);
	mszSchematicSymbol.Init();
	mszSchematicPins.Init();
	mcShapes.Init();
	mapcPortViews.Init();
	mapcHiddenPortViews.Init();
	msBounds.Init();
	masComponents.Init();
}


//////////////////////////////////////////////////////////////////////////
//
// The components belong to their simulations and aren't freed.
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::Kill(void)
{
	size		i;
	CPortView*	pcPortView;

	for (i = 0; i < mapcPortViews.NumElements(); i++)
	{
		pcPortView = mapcPortViews.GetPtr(i);
		SafeKill(pcPortView);
	}
	mapcPortViews.Kill();
	for (i = 0; i < mapcHiddenPortViews.NumElements(); i++)
	{
		pcPortView = mapcHiddenPortViews.GetPtr(i);
		SafeKill(pcPortView);
	}
	mapcHiddenPortViews.Kill();
	mcShapes.Kill();
	mszSchematicPins.Kill();
	mszSchematicSymbol.Kill();
	mszName.Kill();
	for (i = 0; i < masComponents.NumElements(); i++)
	{
		masComponents.Get(i)->apcSupplies.Kill();
	}
	masComponents.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::SaveXML(CXMLWriter* pcWriter)
{
	pcWriter->Begin(GetXMLName());
	SaveXMLAttributes(pcWriter);
	SaveXMLElements(pcWriter);
	pcWriter->End();
}


//////////////////////////////////////////////////////////////////////////
//
// What a view saves inside its element, after its attributes.  Most have
// nothing.
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::SaveXMLElements(CXMLWriter* pcWriter)
{
}


//////////////////////////////////////////////////////////////////////////
//
// The helper that saves and loads the simulation state of this view's
// component; NULL if it keeps none.
//
//////////////////////////////////////////////////////////////////////////
CComponentStateXML* CComponentView::GetComponentStateXML(void) const
{
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// A part that no person works or reads.
//
//////////////////////////////////////////////////////////////////////////
size CComponentView::NumPanelBits(void) { return 0; }
bool CComponentView::IsPanelInput(void) { return false; }
uint64 CComponentView::GetPanel(CCircuitComponent* pcComponent, int64 iTime) { return 0; }
void CComponentView::SetPanel(CTimeline* pcTimeline, CCircuitComponent* pcComponent, uint64 uiValue) { }
size CComponentView::GetPanelBitAt(SFloat64Vec2 sGrid) { return 0; }


//////////////////////////////////////////////////////////////////////////
//
// Subclasses add their properties after these.  Mirrored is only saved
// when it's true, so files from before mirroring are the same, and the
// schematic's symbol and pins when there are any.
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::SaveXMLAttributes(CXMLWriter* pcWriter)
{
	pcWriter->Attribute("name", mszName.Text());
	pcWriter->Attribute("x", msPosition.x);
	pcWriter->Attribute("y", msPosition.y);
	pcWriter->Attribute("rotation", RotationToString(meRotation));
	if (mbMirrored)
	{
		pcWriter->Attribute("mirrored", true);
	}
	if (!mszSchematicSymbol.Empty())
	{
		pcWriter->Attribute("schematicSymbol", mszSchematicSymbol.Text());
	}
	if (!mszSchematicPins.Empty())
	{
		pcWriter->Attribute("schematicPins", mszSchematicPins.Text());
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Called on a view LoadXML has initialised, as LoadXML's Init makes it
// unmirrored.  A missing mirrored attribute is false.
//
//////////////////////////////////////////////////////////////////////////
bool CComponentView::LoadXMLMirrored(CMarkupTag* pcTag)
{
	char*	szMirrored;

	mbMirrored = false;
	szMirrored = pcTag->GetStringAttribute("mirrored");
	if (szMirrored == NULL)
	{
		return true;
	}
	if (!pcTag->GetBoolAttribute("mirrored", &mbMirrored))
	{
		return gcLogger.Error2(__METHOD__, " [", pcTag->GetName(), "] has a mirrored attribute that isn't true or false [", szMirrored, "].", NULL);
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The attributes every view of a kind has that its LoadXML's Init sets to
// their defaults: mirrored, the schematic's symbol and pins, and what
// subclasses add.  Called on a view LoadXML has initialised.
//
//////////////////////////////////////////////////////////////////////////
bool CComponentView::LoadXMLAfterInit(CMarkupTag* pcTag)
{
	mszSchematicSymbol.Set((pcTag->GetStringAttribute("schematicSymbol") != NULL) ? pcTag->GetStringAttribute("schematicSymbol") : "");
	mszSchematicPins.Set((pcTag->GetStringAttribute("schematicPins") != NULL) ? pcTag->GetStringAttribute("schematicPins") : "");
	return LoadXMLMirrored(pcTag);
}


//////////////////////////////////////////////////////////////////////////
//
// The view is in place of pcFrom, so it is from the same symbol of the
// schematic.
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::CopySchematicSymbol(CComponentView* pcFrom)
{
	mszSchematicSymbol.Set(pcFrom->GetSchematicSymbol());
	mszSchematicPins.Set(pcFrom->mszSchematicPins.Text());
}


void CComponentView::SetSchematicSymbol(const char* szSymbol) { mszSchematicSymbol.Set(szSymbol); }
const char* CComponentView::GetSchematicSymbol(void) const { return mszSchematicSymbol.Text(); }


//////////////////////////////////////////////////////////////////////////
//
// The schematic's pin that the port is.  A port has one.
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::AddSchematicPin(const char* szPortName, const char* szNumber)
{
	CChars	szBefore;

	szBefore.Init();
	if (!GetSchematicPin(szPortName, &szBefore))
	{
		mszSchematicPins.AppendList(mszSchematicPins.Empty() ? "" : ",", szPortName, "=", szNumber, NULL);
	}
	szBefore.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Appends the number of the schematic's pin that the port is.  False if it
// isn't known.
//
//////////////////////////////////////////////////////////////////////////
bool CComponentView::GetSchematicPin(const char* szPortName, CChars* pszNumber)
{
	return FindPortText(mszSchematicPins.Text(), szPortName, pszNumber);
}


//////////////////////////////////////////////////////////////////////////
//
// Appends the name of the port that the schematic's pin is.  False if it's
// none.
//
//////////////////////////////////////////////////////////////////////////
bool CComponentView::GetSchematicPort(const char* szNumber, CChars* pszPortName)
{
	CArrayChars	aszPorts;
	CChars*		pszPort;
	size		uiEquals;
	size		i;
	bool		bFound;

	aszPorts.Init();
	aszPorts.Split(mszSchematicPins.Text(), ',');
	bFound = false;
	for (i = 0; (i < aszPorts.NumElements()) && !bFound; i++)
	{
		pszPort = aszPorts.Get(i);
		uiEquals = strcspn(pszPort->Text(), "=");
		//noinspection HelperBypassed: numbers of pins, where IsSamePath is of files.
		bFound = (pszPort->Text()[uiEquals] == '=') && (StringCompare(&pszPort->Text()[uiEquals + 1], szNumber) == 0);
		if (bFound)
		{
			pszPortName->Append(pszPort->Text(), uiEquals);
		}
	}
	aszPorts.Kill();
	return bFound;
}


//////////////////////////////////////////////////////////////////////////
//
// Appends what the port has in a list of them, "1OE=1,1A=2".  False if it
// isn't there.
//
//////////////////////////////////////////////////////////////////////////
bool CComponentView::FindPortText(const char* szPorts, const char* szPortName, CChars* pszText)
{
	const char*	szPort;
	size		uiLength;

	uiLength = strlen(szPortName);
	for (szPort = szPorts; !StrEmpty(szPort); szPort = strchr(szPort, ',') + 1)
	{
		if ((strncmp(szPort, szPortName, uiLength) == 0) && (szPort[uiLength] == '='))
		{
			pszText->Append(&szPort[uiLength + 1], strcspn(&szPort[uiLength + 1], ","));
			return true;
		}
		if (strchr(szPort, ',') == NULL)
		{
			break;
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// The paths of the files the view has (a memory's contents) made relative
// to the folder, to be saved in it, or full from it.  Most have none.
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::ChangeFilePaths(const char* szDirectory, bool bRelative)
{
}


//////////////////////////////////////////////////////////////////////////
//
// What of it ChangeForTest changes.
//
//////////////////////////////////////////////////////////////////////////
ECircuitTestChange CComponentView::GetTestChange(void) { return CTC_None; }


//////////////////////////////////////////////////////////////////////////
//
// Makes its component, in a simulation that has just been made, as a test
// says it is.  False with why not appended to pszReason; most can't be.
//
//////////////////////////////////////////////////////////////////////////
bool CComponentView::ChangeForTest(CCircuitComponent* pcComponent, SCircuitTestPart* psPart, CChars* pszReason)
{
	pszReason->AppendList("nothing of it can be changed", NULL);
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// The properties every view of a kind has that its InitFromProperties'
// Init sets to their defaults (other than mirrored, which isn't a
// property).  Called on a view InitFromProperties has initialised.
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::InitAfterProperties(CComponentProperties* pcProperties)
{
}


//////////////////////////////////////////////////////////////////////////
//
// The attributes SaveXMLAttributes writes.  A missing name is empty.
//
//////////////////////////////////////////////////////////////////////////
bool CComponentView::LoadXMLPlacement(CMarkupTag* pcTag, int32* px, int32* py, ERotation* peRotation, char** pszName)
{
	char*	szRotation;

	*pszName = pcTag->GetStringAttribute("name");
	if (*pszName == NULL)
	{
		*pszName = (char*)"";
	}
	if (!pcTag->GetInt32Attribute("x", px) || !pcTag->GetInt32Attribute("y", py))
	{
		return gcLogger.Error2(__METHOD__, " [", pcTag->GetName(), "] needs whole number x and y attributes.", NULL);
	}
	szRotation = pcTag->GetStringAttribute("rotation");
	*peRotation = StringToRotation(szRotation);
	if (*peRotation == ROT_Cannot)
	{
		return gcLogger.Error2(__METHOD__, " [", pcTag->GetName(), "] has no rotation or an unknown one [", (szRotation != NULL) ? szRotation : "", "].", NULL);
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// One of a box's attributes, whole or not as its vector is.
//
//////////////////////////////////////////////////////////////////////////
static bool GetBoxAttribute(CMarkupTag* pcTag, const char* szName, int32* piValue)
{
	return pcTag->GetInt32Attribute(szName, piValue);
}
static bool GetBoxAttribute(CMarkupTag* pcTag, const char* szName, float64* pfValue)
{
	return pcTag->GetFloat64Attribute(szName, pfValue);
}


//////////////////////////////////////////////////////////////////////////
//
// SaveXMLBox for either box.
//
//////////////////////////////////////////////////////////////////////////
template<class B>
static void SaveBox(CXMLWriter* pcWriter, B* psBox)
{
	pcWriter->Attribute("left", psBox->sMinimum.x);
	pcWriter->Attribute("top", psBox->sMinimum.y);
	pcWriter->Attribute("right", psBox->sMaximum.x);
	pcWriter->Attribute("bottom", psBox->sMaximum.y);
}


//////////////////////////////////////////////////////////////////////////
//
// LoadXMLBox for either box.  szNeeds says what the attributes must be
// ("whole number "), for the error.
//
//////////////////////////////////////////////////////////////////////////
template<class B>
static bool LoadBox(CMarkupTag* pcTag, B* psBox, const char* szMethod, const char* szNeeds)
{
	psBox->Init();
	if (!GetBoxAttribute(pcTag, "left", &psBox->sMinimum.x) || !GetBoxAttribute(pcTag, "top", &psBox->sMinimum.y) ||
		!GetBoxAttribute(pcTag, "right", &psBox->sMaximum.x) || !GetBoxAttribute(pcTag, "bottom", &psBox->sMaximum.y))
	{
		return gcLogger.Error2(szMethod, " [", pcTag->GetName(), "] needs ", szNeeds, "left, top, right and bottom attributes.", NULL);
	}
	if ((psBox->sMaximum.x <= psBox->sMinimum.x) || (psBox->sMaximum.y <= psBox->sMinimum.y))
	{
		return gcLogger.Error2(szMethod, " [", pcTag->GetName(), "] right and bottom must be past left and top.", NULL);
	}
	psBox->bHasBounds = true;
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// The box of a component sized to its text, in its unturned grid space, as
// left, top, right and bottom attributes.
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::SaveXMLBox(CXMLWriter* pcWriter, SInt32Bounds* psBox)
{
	SaveBox(pcWriter, psBox);
}


//////////////////////////////////////////////////////////////////////////
//
// The box SaveXMLBox writes.  It must have some width and height.
//
//////////////////////////////////////////////////////////////////////////
bool CComponentView::LoadXMLBox(CMarkupTag* pcTag, SInt32Bounds* psBox)
{
	return LoadBox(pcTag, psBox, __METHOD__, "whole number ");
}


//////////////////////////////////////////////////////////////////////////
//
// A box in fractions of a grid unit, as SaveXMLBox's whole one.
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::SaveXMLBox(CXMLWriter* pcWriter, SFloat64Bounds* psBox)
{
	SaveBox(pcWriter, psBox);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CComponentView::LoadXMLBox(CMarkupTag* pcTag, SFloat64Bounds* psBox)
{
	return LoadBox(pcTag, psBox, __METHOD__, "");
}


//////////////////////////////////////////////////////////////////////////
//
// Most views make a component in the simulation.
//
//////////////////////////////////////////////////////////////////////////
bool CComponentView::MakesComponent(void)
{
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// NULL unless the view joins its port views to those of other views of
// the same name.
//
//////////////////////////////////////////////////////////////////////////
const char* CComponentView::GetConnectionName(void) const
{
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Adds the bits the view joins; most join none.
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::GetBitJoins(CArrayPortBitJoin* pasJoins)
{
}


//////////////////////////////////////////////////////////////////////////
//
// The next unit of a part placed as its units (see CLogic74UnitView),
// to be placed after this one.  NULL for anything else, or after the
// part's last unit.
//
//////////////////////////////////////////////////////////////////////////
CComponentView* CComponentView::NewNextUnit(void)
{
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// What a person calls the part, to find it by: its type ("AND Gate") but
// for a part with a number of its own ("74HC00") or a subcircuit's
// instance (its circuit's name).
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::AppendPartName(CChars* pszDest)
{
	pszDest->Append(GetType());
}


//////////////////////////////////////////////////////////////////////////
//
// NULL unless the view is an instance of a subcircuit.
//
//////////////////////////////////////////////////////////////////////////
CCircuitInstanceView* CComponentView::GetCircuitInstanceView(void)
{
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// This view if it's an integrated circuit's, otherwise NULL.
//
//////////////////////////////////////////////////////////////////////////
CIntegratedCircuitView* CComponentView::GetIntegratedCircuitView(void)
{
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// This view if it plugs two boards together, otherwise NULL.
//
//////////////////////////////////////////////////////////////////////////
CPlugView* CComponentView::GetPlugView(void)
{
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// Draws the shapes and then the ports over them.
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::Paint(CCircuitPainter* pcPainter)
{
	pcPainter->SetTransform(msPosition, meRotation, mbMirrored);
	PaintShapes(pcPainter);
	PaintPorts(pcPainter);
	pcPainter->ClearTransform();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::PaintShapes(CCircuitPainter* pcPainter)
{
	mcShapes.Paint(pcPainter);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::PaintPorts(CCircuitPainter* pcPainter)
{
	size	i;

	for (i = 0; i < mapcPortViews.NumElements(); i++)
	{
		mapcPortViews.GetPtr(i)->Paint(pcPainter);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The subcircuit simulation to make the component in, as Logicim's
// validateCanCreateComponent and getSubcircuitSimulation.  NULL if the
// view already has a component for the path and circuit simulation or the
// path isn't simulated in it.
//
//////////////////////////////////////////////////////////////////////////
CSubcircuitSimulation* CComponentView::CanCreateComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation)
{
	CSubcircuitSimulation*	pcSimulation;
	CChars					sz;

	if (FindComponent(pcViewPath, pcCircuitSimulation, NULL) != NULL)
	{
		gcLogger.Error2(__METHOD__, " [", GetType(), "] [", mszName.Text(), "] already has a component for this path and simulation.", NULL);
		return NULL;
	}
	pcSimulation = pcViewPath->GetSubcircuitSimulation(pcCircuitSimulation);
	if (pcSimulation == NULL)
	{
		sz.Init();
		pcViewPath->AppendDescription(&sz);
		gcLogger.Error2(__METHOD__, " Path [", sz.Text(), "] isn't simulated in circuit simulation [", pcCircuitSimulation->GetName(), "].", NULL);
		sz.Kill();
	}
	return pcSimulation;
}


//////////////////////////////////////////////////////////////////////////
//
// Remembers the component for the path and circuit simulation, with the
// supplies powering it implicitly (papcSupplies may be NULL), and gives
// each port view its ports, as Logicim's postCreateComponent.
//
//////////////////////////////////////////////////////////////////////////
bool CComponentView::PostCreateComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation, CCircuitComponent* pcComponent, CArrayCircuitComponentPtr* papcSupplies)
{
	size					i;
	bool					bResult;
	SViewPathComponent*		psComponent;

	psComponent = masComponents.Add();
	psComponent->pcViewPath = pcViewPath;
	psComponent->pcCircuitSimulation = pcCircuitSimulation;
	psComponent->pcComponent = pcComponent;
	psComponent->apcSupplies.Init();
	if (papcSupplies != NULL)
	{
		for (i = 0; i < papcSupplies->NumElements(); i++)
		{
			psComponent->apcSupplies.Add(papcSupplies->GetPtr(i));
		}
	}

	bResult = true;
	for (i = 0; i < mapcPortViews.NumElements(); i++)
	{
		bResult &= mapcPortViews.GetPtr(i)->Connect(pcViewPath, pcCircuitSimulation, pcComponent);
	}
	for (i = 0; i < mapcHiddenPortViews.NumElements(); i++)
	{
		bResult &= mapcHiddenPortViews.GetPtr(i)->Connect(pcViewPath, pcCircuitSimulation, pcComponent);
	}
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Forgets the component, which its simulation still owns.
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::DisconnectComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation)
{
	size					i;
	size					uiIndex;
	SViewPathComponent*		psComponent;

	for (i = 0; i < mapcPortViews.NumElements(); i++)
	{
		mapcPortViews.GetPtr(i)->Disconnect(pcViewPath, pcCircuitSimulation);
	}
	for (i = 0; i < mapcHiddenPortViews.NumElements(); i++)
	{
		mapcHiddenPortViews.GetPtr(i)->Disconnect(pcViewPath, pcCircuitSimulation);
	}
	psComponent = FindComponent(pcViewPath, pcCircuitSimulation, &uiIndex);
	if (psComponent != NULL)
	{
		psComponent->apcSupplies.Kill();
		masComponents.RemoveAt(uiIndex, true);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Takes the component, and the supplies powering it implicitly, out of
// the running simulation, as Logicim's
// disconnectViewAndDestroyComponents.
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::DestroyComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation)
{
	SViewPathComponent*			psComponent;
	CCircuitComponent*			pcComponent;
	CArrayCircuitComponentPtr	apcSupplies;
	size						i;

	psComponent = FindComponent(pcViewPath, pcCircuitSimulation, NULL);
	if (psComponent == NULL)
	{
		return;
	}

	pcComponent = psComponent->pcComponent;
	apcSupplies.Init();
	for (i = 0; i < psComponent->apcSupplies.NumElements(); i++)
	{
		apcSupplies.Add(psComponent->apcSupplies.GetPtr(i));
	}
	DisconnectComponent(pcViewPath, pcCircuitSimulation);

	DestroySimulatedComponent(pcComponent, pcCircuitSimulation);
	for (i = 0; i < apcSupplies.NumElements(); i++)
	{
		DestroySimulatedComponent(apcSupplies.GetPtr(i), pcCircuitSimulation);
	}
	apcSupplies.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Its events go, the ports on its traces see its ports go, and it's
// removed from the circuit, which frees it.
//
//////////////////////////////////////////////////////////////////////////
void DestroySimulatedComponent(CCircuitComponent* pcComponent, CCircuitSimulation* pcCircuitSimulation)
{
	CTimeline*	pcTimeline;

	pcTimeline = pcCircuitSimulation->GetTimeline();
	pcComponent->Disconnect(pcTimeline);
	pcComponent->DisconnectPorts(pcTimeline);
	pcCircuitSimulation->GetCircuit()->Remove(pcComponent);
}


//////////////////////////////////////////////////////////////////////////
//
// NULL if the view has no component for the path and circuit simulation.
//
//////////////////////////////////////////////////////////////////////////
CCircuitComponent* CComponentView::GetComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation)
{
	SViewPathComponent*		psComponent;

	psComponent = FindComponent(pcViewPath, pcCircuitSimulation, NULL);
	if (psComponent == NULL)
	{
		return NULL;
	}
	return psComponent->pcComponent;
}


//////////////////////////////////////////////////////////////////////////
//
// The component of the path and circuit simulation being drawn.
//
//////////////////////////////////////////////////////////////////////////
CCircuitComponent* CComponentView::GetComponent(CCircuitPainter* pcPainter)
{
	return GetComponent(pcPainter->GetViewPath(), pcPainter->GetCircuitSimulation());
}


//////////////////////////////////////////////////////////////////////////
//
// How many paths and circuit simulations the view has components for.
//
//////////////////////////////////////////////////////////////////////////
size CComponentView::NumComponents(void) const
{
	return masComponents.NumElements();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
SViewPathComponent* CComponentView::FindComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation, size* puiIndex)
{
	return FindViewPathSimulation(&masComponents, pcViewPath, pcCircuitSimulation, puiIndex);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::SetPosition(int32 x, int32 y)
{
	msPosition.Init(x, y);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
SInt32Vec2 CComponentView::GetPosition(void) const
{
	return msPosition;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::SetRotation(ERotation eRotation)
{
	meRotation = eRotation;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
ERotation CComponentView::GetRotation(void) const
{
	return meRotation;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::SetMirrored(bool bMirrored)
{
	mbMirrored = bMirrored;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CComponentView::IsMirrored(void) const
{
	return mbMirrored;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CComponentView::GetName(void) const
{
	return mszName.Text();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CComponentShapes* CComponentView::GetShapes(void)
{
	return &mcShapes;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CPortView* CComponentView::AddPortView(const char* szPortName, int32 x, int32 y)
{
	CPortView*	pcPortView;

	pcPortView = NewMalloc<CPortView>();
	pcPortView->Init(this, szPortName, x, y);
	mapcPortViews.Add(pcPortView);
	return pcPortView;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CPortView* CComponentView::AddPortView(CArrayChars* paszPortNames, int32 x, int32 y)
{
	CPortView*	pcPortView;

	pcPortView = NewMalloc<CPortView>();
	pcPortView->Init(this, paszPortNames, x, y);
	mapcPortViews.Add(pcPortView);
	return pcPortView;
}


//////////////////////////////////////////////////////////////////////////
//
// A port view for szPortName that isn't drawn and joins the nets named
// szConnectionName, as a chip's hidden power pin joins its rail.
//
//////////////////////////////////////////////////////////////////////////
CPortView* CComponentView::AddHiddenPortView(const char* szPortName, const char* szConnectionName)
{
	CPortView*	pcPortView;

	pcPortView = NewMalloc<CPortView>();
	pcPortView->Init(this, szPortName, 0, 0);
	pcPortView->SetHidden(szConnectionName);
	mapcHiddenPortViews.Add(pcPortView);
	return pcPortView;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
size CComponentView::NumPortViews(void) const
{
	return mapcPortViews.NumElements();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
size CComponentView::NumHiddenPortViews(void) const { return mapcHiddenPortViews.NumElements(); }
CPortView* CComponentView::GetHiddenPortView(size uiIndex) { return mapcHiddenPortViews.SafeGetPtr(uiIndex); }


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CPortView* CComponentView::GetPortView(size uiIndex)
{
	return mapcPortViews.SafeGetPtr(uiIndex);
}


//////////////////////////////////////////////////////////////////////////
//
// The port view holding the named port.
//
//////////////////////////////////////////////////////////////////////////
CPortView* CComponentView::GetPortView(const char* szPortName)
{
	size		i;
	size		j;
	CPortView*	pcPortView;

	for (i = 0; i < mapcPortViews.NumElements(); i++)
	{
		pcPortView = mapcPortViews.GetPtr(i);
		for (j = 0; j < pcPortView->NumPortNames(); j++)
		{
			if (StringCompare(pcPortView->GetPortName(j), szPortName) == 0)
			{
				return pcPortView;
			}
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// The box around the shapes and ports, facing East about the position.
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::CalculateBounds(void)
{
	size	i;

	msBounds.Init();
	mcShapes.IncludeBounds(&msBounds);
	for (i = 0; i < mapcPortViews.NumElements(); i++)
	{
		mapcPortViews.GetPtr(i)->IncludeBounds(&msBounds);
	}
	IncludeExtraBounds(&msBounds);
}


//////////////////////////////////////////////////////////////////////////
//
// The box, in the circuit's grid space, of everything the view draws: its
// bounding box and the text outside it (a part's name over it, a label's
// words), which the bounding box leaves out.  It's measured by painting
// the view, unsimulated, at a zoom of COMPONENT_IMPORT_BOX_ZOOM.  An importer keeps
// other components and wires out of it, so the text stays readable.
//
//////////////////////////////////////////////////////////////////////////
bool CComponentView::GetImportBoundingBox(CCircuitFonts* pcFonts, SFloat64Bounds* psBox)
{
	Ptr<CGeometryMap>	pMap;
	Ptr<CSpriteMap>		pSprites;
	CCircuitViewport	cViewport;
	CCircuitColours		cColours;
	CCircuitPainter		cPainter;
	CInt32Rect			cPixels;

	GetBoundingBox(psBox);

	pMap = OPMalloc<CGeometryMap>();
	pSprites = OPMalloc<CSpriteMap>();
	cViewport.Init(0, 0);
	cViewport.SetZoom(COMPONENT_IMPORT_BOX_ZOOM);
	cColours.InitLogicim();
	cPainter.Init(&cViewport, &pMap, &pSprites, &cColours, pcFonts, NULL, NULL);
	Paint(&cPainter);
	cPainter.Kill();

	if (pMap->GetBounds(&cPixels))
	{
		IncludePixelBounds(&cViewport, &cPixels, psBox);
	}
	if (pSprites->GetFullDestBounds(&cPixels))
	{
		IncludePixelBounds(&cViewport, &cPixels, psBox);
	}

	cColours.Kill();
	cViewport.Kill();
	pSprites = NULL;
	pMap = NULL;
	return psBox->bHasBounds;
}


//////////////////////////////////////////////////////////////////////////
//
// Grows the grid box to hold the screen pixels.
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::IncludePixelBounds(CCircuitViewport* pcViewport, CInt32Rect* pcPixels, SFloat64Bounds* psBounds)
{
	SFloat64Vec2	sScreen;
	SFloat64Vec2	sGrid;

	sScreen.Init(pcPixels->msTopLeft.x, pcPixels->msTopLeft.y);
	pcViewport->ScreenToGrid(&sGrid, &sScreen);
	psBounds->Include(sGrid.x, sGrid.y);
	sScreen.Init(pcPixels->msBottomRight.x, pcPixels->msBottomRight.y);
	pcViewport->ScreenToGrid(&sGrid, &sScreen);
	psBounds->Include(sGrid.x, sGrid.y);
}


//////////////////////////////////////////////////////////////////////////
//
// For subclasses whose box reaches past their shapes.
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::IncludeExtraBounds(SFloat64Bounds* psBounds)
{
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CComponentView::GetLocalBounds(SFloat64Bounds* psBox)
{
	*psBox = msBounds;
	return msBounds.bHasBounds;
}


//////////////////////////////////////////////////////////////////////////
//
// In the circuit's grid space, mirrored, turned and moved.  False, and
// psBox holding nothing, if the view has no bounds.
//
//////////////////////////////////////////////////////////////////////////
bool CComponentView::GetBoundingBox(SFloat64Bounds* psBox)
{
	SFloat64Vec2	sCorner;

	psBox->Init();
	if (!msBounds.bHasBounds)
	{
		return false;
	}

	sCorner = msBounds.sMinimum;
	TransformPoint(meRotation, mbMirrored, &sCorner);
	psBox->Include(sCorner.x + msPosition.x, sCorner.y + msPosition.y);
	sCorner = msBounds.sMaximum;
	TransformPoint(meRotation, mbMirrored, &sCorner);
	psBox->Include(sCorner.x + msPosition.x, sCorner.y + msPosition.y);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Its name, the property every component has, as Logicim's
// ComponentProperties.  Views add theirs after it.
//
//////////////////////////////////////////////////////////////////////////
void CComponentView::GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	pcProperties->AddText("name", mszName.Text());
}


//////////////////////////////////////////////////////////////////////////
//
// The view as the editor places it new, with Logicim's initial properties
// for it (its ViewFactory's createInitialProperties) and a name no other
// component of the circuit has where it needs one (see
// ComponentPlacement.h).  Views measured with fonts are measured with
// pcFonts.  False for a view that isn't placed on its own: a 74 series
// view needs its part type and a subcircuit instance its subcircuit.
//
//////////////////////////////////////////////////////////////////////////
bool CComponentView::InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts)
{
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// Initialises the view, which must be new, from its properties, as
// Logicim's ViewFactory makes a view from new properties.  Fails for a view
// with no properties of its own.
//
//////////////////////////////////////////////////////////////////////////
bool CComponentView::InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	return false;
}
