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
#include <math.h>
#include "BaseLib/ConstructorCall.h"
#include "BaseLib/Logger.h"
#include "BaseLib/StringHelper.h"
#include "MicroprocessorLib/IntegratedCircuit.h"
#include "MicroprocessorLib/FamilyVoltageConfigurationStore.h"
#include "MicroprocessorLib/PowerSource.h"
#include "MicroprocessorLib/PowerInPort.h"
#include "MicroprocessorLib/PowerOutPort.h"
#include "MicroprocessorLib/PowerPinNames.h"
#include "MicroprocessorLib/SubcircuitSimulation.h"
#include "MicroprocessorLib/Circuit.h"
#include "ComponentStateXML.h"
#include "CircuitTextMarkupParser.h"
#include "ComponentPlacement.h"
#include "IntegratedCircuitView.h"


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CIntegratedCircuitView::Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts)
{
	CComponentView::Init(x, y, eRotation, szName);
	mszFamily.Init(szFamily);
	mbExplicitPowerPorts = bExplicitPowerPorts;
	mfImpliedVcc = 0;
	mszVccRail.Init();
	mszGndRail.Init();
	mfSecondImpliedVcc = 0;
	mszSecondVccRail.Init();
	mszSeriesResistors.Init();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CIntegratedCircuitView::Kill(void)
{
	mszSeriesResistors.Kill();
	mszSecondVccRail.Kill();
	mszGndRail.Kill();
	mszVccRail.Kill();
	mszFamily.Kill();
	CComponentView::Kill();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CIntegratedCircuitView::SaveXMLAttributes(CXMLWriter* pcWriter)
{
	CComponentView::SaveXMLAttributes(pcWriter);
	pcWriter->Attribute("family", mszFamily.Text());
	pcWriter->Attribute("explicitPowerPorts", mbExplicitPowerPorts);
	if (mfImpliedVcc > 0)
	{
		pcWriter->Attribute("impliedVCC", mfImpliedVcc);
	}
	if (mfSecondImpliedVcc > 0)
	{
		pcWriter->Attribute("impliedVCCB", mfSecondImpliedVcc);
	}
	if (HasPowerRails())
	{
		pcWriter->Attribute("vccRail", mszVccRail.Text());
		pcWriter->Attribute("gndRail", mszGndRail.Text());
		if (!mszSecondVccRail.Empty())
		{
			pcWriter->Attribute("vccBRail", mszSecondVccRail.Text());
		}
	}
	if (!mszSeriesResistors.Empty())
	{
		pcWriter->Attribute("seriesResistors", mszSeriesResistors.Text());
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The implied Vccs, rails and series resistors, after what every view loads.  Only saved
// when there are any, so files from before are the same: missing is the
// family's default.
//
//////////////////////////////////////////////////////////////////////////
bool CIntegratedCircuitView::LoadXMLAfterInit(CMarkupTag* pcTag)
{
	if (!CComponentView::LoadXMLAfterInit(pcTag))
	{
		return false;
	}
	if (pcTag->GetStringAttribute("vccRail") != NULL)
	{
		if (pcTag->GetStringAttribute("gndRail") == NULL)
		{
			return gcLogger.Error2(__METHOD__, " [", pcTag->GetName(), "] has a vccRail and needs a gndRail.", NULL);
		}
		SetPowerRails(pcTag->GetStringAttribute("vccRail"), pcTag->GetStringAttribute("gndRail"), pcTag->GetStringAttribute("vccBRail"));
	}
	mszSeriesResistors.Set((pcTag->GetStringAttribute("seriesResistors") != NULL) ? pcTag->GetStringAttribute("seriesResistors") : "");
	return LoadImpliedVcc(pcTag, "impliedVCC", &mfImpliedVcc) && LoadImpliedVcc(pcTag, "impliedVCCB", &mfSecondImpliedVcc);
}


//////////////////////////////////////////////////////////////////////////
//
// 0 if the tag has no attribute szName.
//
//////////////////////////////////////////////////////////////////////////
//noinspection NearDuplicate: an attribute that may be missing, as LoadXMLMirrored's, but of another type and range.
bool CIntegratedCircuitView::LoadImpliedVcc(CMarkupTag* pcTag, const char* szName, float32* pfImpliedVcc)
{
	*pfImpliedVcc = 0;
	if (pcTag->GetStringAttribute(szName) == NULL)
	{
		return true;
	}
	if (!pcTag->GetFloat32Attribute(szName, pfImpliedVcc) || (*pfImpliedVcc < 0))
	{
		*pfImpliedVcc = 0;
		return gcLogger.Error2(__METHOD__, " [", pcTag->GetName(), "] ", szName, " must be a voltage, 0 or more.", NULL);
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Its power ports, hidden, join the nets of szVccRail and szGndRail (and
// szSecondVccRail, for one with two supplies, which needs it) rather than
// its own supplies.  Not for an IC whose power ports are explicit, which
// are wired.  Set once.
//
//////////////////////////////////////////////////////////////////////////
void CIntegratedCircuitView::SetPowerRails(const char* szVccRail, const char* szGndRail, const char* szSecondVccRail)
{
	if (mbExplicitPowerPorts || HasPowerRails() || StrEmpty(szVccRail) || StrEmpty(szGndRail) || (HasTwoSupplies() && StrEmpty(szSecondVccRail)))
	{
		return;
	}
	mszVccRail.Set(szVccRail);
	mszGndRail.Set(szGndRail);
	AddHiddenPortView(POWER_PIN_VCC, szVccRail);
	AddHiddenPortView(POWER_PIN_GND, szGndRail);
	if (HasTwoSupplies())
	{
		mszSecondVccRail.Set(szSecondVccRail);
		AddHiddenPortView(POWER_PIN_VCC_B, szSecondVccRail);
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CIntegratedCircuitView::InitAfterProperties(CComponentProperties* pcProperties)
{
	CComponentView::InitAfterProperties(pcProperties);
	SetImpliedVcc((float32)pcProperties->GetFloat("impliedVCC", mfImpliedVcc));
	SetSecondImpliedVcc((float32)pcProperties->GetFloat("impliedVCCB", mfSecondImpliedVcc));
	if (!StrEmpty(pcProperties->GetText("vccRail", "")) && !StrEmpty(pcProperties->GetText("gndRail", "")))
	{
		SetPowerRails(pcProperties->GetText("vccRail", ""), pcProperties->GetText("gndRail", ""), pcProperties->GetText("vccBRail", ""));
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CComponentStateXML* CIntegratedCircuitView::GetComponentStateXML(void) const
{
	return &gcIntegratedCircuitStateXML;
}


//////////////////////////////////////////////////////////////////////////
//
// Power ports are implicit unless the tag says otherwise.
//
//////////////////////////////////////////////////////////////////////////
bool CIntegratedCircuitView::LoadXMLFamily(CMarkupTag* pcTag, char** pszFamily, bool* pbExplicitPowerPorts)
{
	*pszFamily = pcTag->GetStringAttribute("family");
	if ((*pszFamily == NULL) || ((*pszFamily)[0] == '\0'))
	{
		return gcLogger.Error2(__METHOD__, " [", pcTag->GetName(), "] needs a family attribute.", NULL);
	}
	if (pcTag->GetStringAttribute("explicitPowerPorts") == NULL)
	{
		*pbExplicitPowerPorts = false;
	}
	else if (!pcTag->GetBoolAttribute("explicitPowerPorts", pbExplicitPowerPorts))
	{
		return gcLogger.Error2(__METHOD__, " [", pcTag->GetName(), "] explicitPowerPorts must be true or false.", NULL);
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Its placement and family, as every IC is saved with.
//
//////////////////////////////////////////////////////////////////////////
bool CIntegratedCircuitView::LoadIntegratedCircuitXML(CMarkupTag* pcTag, SIntegratedCircuitXML* psIntegratedCircuit)
{
	return LoadXMLPlacement(pcTag, &psIntegratedCircuit->x, &psIntegratedCircuit->y, &psIntegratedCircuit->eRotation, &psIntegratedCircuit->szName) &&
		   LoadXMLFamily(pcTag, &psIntegratedCircuit->szFamily, &psIntegratedCircuit->bExplicitPowerPorts);
}


//////////////////////////////////////////////////////////////////////////
//
// The placement and the name and family properties, the IC's own as
// they are for any missing.
//
//////////////////////////////////////////////////////////////////////////
void CIntegratedCircuitView::GetIntegratedCircuitProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SIntegratedCircuitXML* psIntegratedCircuit)
{
	psIntegratedCircuit->x = x;
	psIntegratedCircuit->y = y;
	psIntegratedCircuit->eRotation = eRotation;
	psIntegratedCircuit->szName = (char*)pcProperties->GetText("name", "");
	psIntegratedCircuit->szFamily = (char*)pcProperties->GetText("family", HasFamily() ? "" : PLACED_FAMILY);
	psIntegratedCircuit->bExplicitPowerPorts = pcProperties->GetBoolean("explicitPowerPorts", mbExplicitPowerPorts);
}


//////////////////////////////////////////////////////////////////////////
//
// An IC saved with only its placement and family (see
// InitIntegratedCircuit).
//
//////////////////////////////////////////////////////////////////////////
bool CIntegratedCircuitView::LoadXML(CMarkupTag* pcTag)
{
	SIntegratedCircuitXML	sIntegratedCircuit;

	if (!LoadIntegratedCircuitXML(pcTag, &sIntegratedCircuit))
	{
		return false;
	}
	return InitIntegratedCircuit(&sIntegratedCircuit);
}


//////////////////////////////////////////////////////////////////////////
//
// An IC with only placement, name and family properties (see
// InitIntegratedCircuit).
//
//////////////////////////////////////////////////////////////////////////
bool CIntegratedCircuitView::InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	SIntegratedCircuitXML	sIntegratedCircuit;

	GetIntegratedCircuitProperties(x, y, eRotation, pcProperties, &sIntegratedCircuit);
	return InitIntegratedCircuit(&sIntegratedCircuit);
}


//////////////////////////////////////////////////////////////////////////
//
// A chip made from only its placement and family (see
// InitIntegratedCircuit): of the placed family, with implicit power and
// the next free reference.
//
//////////////////////////////////////////////////////////////////////////
bool CIntegratedCircuitView::InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts)
{
	SIntegratedCircuitXML	sIntegratedCircuit;
	CChars					szName;
	bool					bResult;

	szName.Init();
	GetFreeReference(&szName, pcCircuit, PLACED_REFERENCE);
	sIntegratedCircuit.x = x;
	sIntegratedCircuit.y = y;
	sIntegratedCircuit.eRotation = eRotation;
	sIntegratedCircuit.szName = szName.Text();
	sIntegratedCircuit.szFamily = (char*)PLACED_FAMILY;
	sIntegratedCircuit.bExplicitPowerPorts = false;
	bResult = InitIntegratedCircuit(&sIntegratedCircuit);
	szName.Kill();
	return bResult;
}


//////////////////////////////////////////////////////////////////////////
//
// Made from only its placement and family, by an IC that has nothing
// else to be saved with, so LoadXML and InitFromProperties needn't be its
// own.  An IC with more overrides those instead.
//
//////////////////////////////////////////////////////////////////////////
bool CIntegratedCircuitView::InitIntegratedCircuit(SIntegratedCircuitXML* psIntegratedCircuit)
{
	return gcLogger.Error2(__METHOD__, " [", GetType(), "] isn't made from only its placement and family.", NULL);
}


//////////////////////////////////////////////////////////////////////////
//
// Makes the IC in the path's subcircuit simulation and connects the port
// views to it.
//
//////////////////////////////////////////////////////////////////////////
CCircuitComponent* CIntegratedCircuitView::CreateComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation, CFamilyVoltageConfigurationStore* pcFamilies)
{
	CFamilyVoltageConfiguration*	pcFamily;
	CIntegratedCircuit*				pcIntegratedCircuit;
	CSubcircuitSimulation*			pcSimulation;
	CArrayCircuitComponentPtr		apcSupplies;
	CChars							szPart;
	bool							bResult;

	pcSimulation = CanCreateComponent(pcViewPath, pcCircuitSimulation);
	if (pcSimulation == NULL)
	{
		return NULL;
	}

	pcFamily = pcFamilies->GetPart(mszFamily.Text(), GetPartType());
	if (pcFamily == NULL)
	{
		gcLogger.Error2(__METHOD__, " Cannot find family [", mszFamily.Text(), "].", NULL);
		return NULL;
	}

	pcIntegratedCircuit = CreateIntegratedCircuit(pcSimulation, pcFamily);
	if (pcIntegratedCircuit == NULL)
	{
		return NULL;
	}

	szPart.Init();
	AppendTimedPart(&szPart);
	pcIntegratedCircuit->SetPartNumber(szPart.Text());
	szPart.Kill();
	SetSeriesResistors(pcIntegratedCircuit);
	apcSupplies.Init();
	if (!mbExplicitPowerPorts && !HasPowerRails())
	{
		if (!PowerImplicitly(pcIntegratedCircuit, pcFamily, &apcSupplies))
		{
			//Nothing points to the IC yet, so removing it frees it.
			apcSupplies.Kill();
			pcSimulation->GetCircuit()->Remove(pcIntegratedCircuit);
			return NULL;
		}
	}

	bResult = PostCreateComponent(pcViewPath, pcCircuitSimulation, pcIntegratedCircuit, &apcSupplies);
	apcSupplies.Kill();
	if (!bResult)
	{
		return NULL;
	}
	return pcIntegratedCircuit;
}


//////////////////////////////////////////////////////////////////////////
//
// Gives the output its series resistor, in ohms, for the components made
// from now on.
//
//////////////////////////////////////////////////////////////////////////
void CIntegratedCircuitView::AddSeriesResistor(const char* szPortName, float32 fOhms)
{
	mszSeriesResistors.AppendList(mszSeriesResistors.Empty() ? "" : ",", szPortName, "=", NULL);
	mszSeriesResistors.Append(fOhms);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CIntegratedCircuitView::SetSeriesResistors(CIntegratedCircuit* pcIntegratedCircuit)
{
	CChars		szOhms;
	CPort*		pcPort;
	size		i;

	for (i = 0; (i < pcIntegratedCircuit->NumPorts()) && !mszSeriesResistors.Empty(); i++)
	{
		pcPort = pcIntegratedCircuit->GetPort(i);
		szOhms.Init();
		if (pcPort->IsLogicPort() && FindPortText(mszSeriesResistors.Text(), pcPort->GetName(), &szOhms))
		{
			((CLogicPort*)pcPort)->SetSeriesResistance((float32)atof(szOhms.Text()));
		}
		szOhms.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CIntegratedCircuitView::CopySchematicSymbol(CComponentView* pcFrom)
{
	CComponentView::CopySchematicSymbol(pcFrom);
	if (pcFrom->GetIntegratedCircuitView() != NULL)
	{
		mszSeriesResistors.Set(pcFrom->GetIntegratedCircuitView()->mszSeriesResistors.Text());
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A supply at the implied Vcc (the family's default voltage without one)
// and a ground, on traces of their own, and a supply at the second
// implied Vcc if it has two.
//
//////////////////////////////////////////////////////////////////////////
bool CIntegratedCircuitView::PowerImplicitly(CIntegratedCircuit* pcIntegratedCircuit, CFamilyVoltageConfiguration* pcFamily, CArrayCircuitComponentPtr* papcSupplies)
{
	CSubcircuitSimulation*	pcSimulation;
	CPins*					pcPins;

	pcSimulation = pcIntegratedCircuit->GetContainingSubcircuitSimulation();
	pcPins = pcIntegratedCircuit->GetPins();
	if (!PowerPortsImplicitly(pcSimulation, pcPins->GetVoltageCommon(), pcPins->GetVoltageGround(), pcFamily, papcSupplies, mfImpliedVcc))
	{
		return false;
	}
	if (pcPins->GetSecondVoltageCommon() != NULL)
	{
		AddImplicitSupply(pcSimulation, pcPins->GetSecondVoltageCommon(), (mfSecondImpliedVcc > 0) ? mfSecondImpliedVcc : pcFamily->GetDefaultVoltageConfiguration(DEFAULT_LOGIC_LEVEL)->GetVcc(), papcSupplies);
	}
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// A supply at fVcc (if it's 0, the family's default voltage) on pcCommon
// and a ground on pcGround, on traces of their own.  The supplies are
// added to papcSupplies.
//
//////////////////////////////////////////////////////////////////////////
bool PowerPortsImplicitly(CSubcircuitSimulation* pcSimulation, CPort* pcCommon, CPort* pcGround, CFamilyVoltageConfiguration* pcFamily, CArrayCircuitComponentPtr* papcSupplies, float32 fVcc)
{
	CVoltageConfiguration*	pcVoltage;

	pcVoltage = pcFamily->GetDefaultVoltageConfiguration(DEFAULT_LOGIC_LEVEL);
	if (pcVoltage == NULL)
	{
		return gcLogger.Error2(__METHOD__, " Family [", pcFamily->GetFamily(), "] has no default voltage; its power ports must be explicit.", NULL);
	}

	AddImplicitSupply(pcSimulation, pcCommon, (fVcc > 0) ? fVcc : pcVoltage->GetVcc(), papcSupplies);
	AddImplicitSupply(pcSimulation, pcGround, 0.0f, papcSupplies);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// A supply of fVoltage on a trace of its own with pcPort, added to
// papcSupplies, which go with the component the port is on.
//
//////////////////////////////////////////////////////////////////////////
void AddImplicitSupply(CSubcircuitSimulation* pcSimulation, CPort* pcPort, float32 fVoltage, CArrayCircuitComponentPtr* papcSupplies)
{
	CTrace*			pcTrace;
	CPowerSource*	pcPower;

	pcTrace = pcSimulation->GetCircuit()->AddTrace();
	pcPort->Connect(pcTrace, false);
	pcPower = &OTMalloc<CPowerSource>(pcSimulation, "", fVoltage);
	pcPower->GetPowerOutPort()->Connect(pcTrace, false);
	papcSupplies->Add(pcPower);
}


//////////////////////////////////////////////////////////////////////////
//
// VCC on the top of the shapes and GND on the bottom, in the middle, and a
// second supply's VCC two grid units right of the first.  Call after the
// shapes are added.
//
//////////////////////////////////////////////////////////////////////////
void CIntegratedCircuitView::CreatePowerPortViews(void)
{
	SFloat64Bounds	sBounds;
	int32			iTop;
	int32			iBottom;

	if (!mbExplicitPowerPorts)
	{
		return;
	}

	sBounds.Init();
	mcShapes.IncludeBounds(&sBounds);
	iTop = (int32)floor(sBounds.sMinimum.y);
	iBottom = (int32)ceil(sBounds.sMaximum.y);

	AddPortView(POWER_PIN_VCC, 0, iTop);
	AddPortView(POWER_PIN_GND, 0, iBottom);
	if (HasTwoSupplies())
	{
		AddPortView(POWER_PIN_VCC_B, 2, iTop);
		mcShapes.AddLine(2, iTop, 2, iTop + 1);
	}
	mcShapes.AddLine(0, iTop, 0, iTop + 1);
	mcShapes.AddLine(0, iBottom, 0, iBottom - 1);
}


//////////////////////////////////////////////////////////////////////////
//
// Ports down the left and right of the component with a label each, as
// Logicim's createLeftAndRightPortViews and createPortLabels.  The left
// ports are at x iLeftX from y iLeftStart down, iStep apart, facing West,
// and the right ports at x iRightX from y iRightStart, facing East.
// Labels are 0.6 inside the ports, reading inwards.
//
//////////////////////////////////////////////////////////////////////////
void CIntegratedCircuitView::CreateLabelledPortViews(SPortViewCreator* asLeft, size uiNumLeft, SPortViewCreator* asRight, size uiNumRight, int32 iLeftX, int32 iRightX, int32 iLeftStart, int32 iRightStart, int32 iStep)
{
	size		i;
	int32		y;
	CPortView*	pcPortView;
	float64		fLeftLabel;
	float64		fRightLabel;

	fLeftLabel = (iLeftX < iRightX) ? iLeftX + 0.6 : iLeftX - 0.6;
	fRightLabel = (iLeftX < iRightX) ? iRightX - 0.6 : iRightX + 0.6;

	y = iLeftStart;
	for (i = 0; i < uiNumLeft; i++)
	{
		pcPortView = CreateLabelledPortView(&asLeft[i], iLeftX, y, ROT_West);
		mcShapes.AddText(fLeftLabel, y, pcPortView->GetText(), CF_SansSerif, PORT_LABEL_FONT_SIZE, TA_Left);
		y += iStep;
	}

	y = iRightStart;
	for (i = 0; i < uiNumRight; i++)
	{
		pcPortView = CreateLabelledPortView(&asRight[i], iRightX, y, ROT_East);
		mcShapes.AddText(fRightLabel, y, pcPortView->GetText(), CF_SansSerif, PORT_LABEL_FONT_SIZE, TA_Right);
		y += iStep;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The port view's label, clock wedge and inverted bubble as psCreator says,
// the bubble and the wedge on the eInvertFacing side.
//
//////////////////////////////////////////////////////////////////////////
void CIntegratedCircuitView::LabelPortView(CPortView* pcPortView, SPortViewCreator* psCreator, ERotation eInvertFacing)
{
	CChars	szText;

	if (psCreator->bInverted && !StrEmpty(psCreator->szText) && !HasCircuitOverline(psCreator->szText))
	{
		//An active low port's label is overlined as well as bubbled, as KiCad's.
		szText.Init("~{");
		szText.Append(psCreator->szText);
		szText.Append('}');
		pcPortView->SetText(szText.Text());
		szText.Kill();
	}
	else
	{
		pcPortView->SetText(psCreator->szText);
	}
	if (psCreator->bClock)
	{
		pcPortView->SetClock(eInvertFacing);
	}
	if (psCreator->bInverted)
	{
		pcPortView->SetInverting(eInvertFacing);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// eInvertFacing is the way the port faces out of the component: an
// inverted port's bubble and a clock's notch go that way.
//
//////////////////////////////////////////////////////////////////////////
CPortView* CIntegratedCircuitView::CreateLabelledPortView(SPortViewCreator* psCreator, int32 x, int32 y, ERotation eInvertFacing)
{
	CPortView*		pcPortView;
	CArrayChars		aszNames;
	CChars			szName;
	int				i;

	if (psCreator->iPortCount == 1)
	{
		pcPortView = AddPortView(psCreator->szName, x, y);
	}
	else
	{
		aszNames.Init();
		for (i = 0; i < psCreator->iPortCount; i++)
		{
			szName.Init(psCreator->szName);
			szName.Append(' ');
			szName.Append(i);
			aszNames.Add(szName.Text());
			szName.Kill();
		}
		pcPortView = AddPortView(&aszNames, x, y);
		aszNames.Kill();
	}
	LabelPortView(pcPortView, psCreator, eInvertFacing);
	return pcPortView;
}


//////////////////////////////////////////////////////////////////////////
//
// A named value in a small box on the line at y, as Logicim's DetailView:
// the name left of the middle and the value in a box running iWidth grid
// units right from it.  Returns the value text's shape.
//
//////////////////////////////////////////////////////////////////////////
size CIntegratedCircuitView::AddDetail(float64 y, int32 iWidth, const char* szName, const char* szValue)
{
	CChars				szLabel;
	SComponentShape*	psShape;
	size				uiValueText;

	szLabel.Init(szName);
	szLabel.Append(": ");
	mcShapes.AddText(0, y, szLabel.Text(), CF_SansSerif, PORT_LABEL_FONT_SIZE, TA_Right);
	szLabel.Kill();

	psShape = mcShapes.AddRectangle(0, y - 0.6, iWidth, y + 0.6, true, true);
	psShape->fLineWidth = 1;
	psShape->eFill = SC_Background;

	uiValueText = mcShapes.NumShapes();
	psShape = mcShapes.AddText(0.6, y, szValue, CF_Monospaced, PORT_LABEL_FONT_SIZE, TA_Left);
	psShape->eBorder = SC_CommentText;
	return uiValueText;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CIntegratedCircuitView::GetFamily(void) const { return mszFamily.Text(); }
bool CIntegratedCircuitView::IsExplicitPowerPorts(void) const { return mbExplicitPowerPorts; }
CIntegratedCircuitView* CIntegratedCircuitView::GetIntegratedCircuitView(void) { return this; }
void CIntegratedCircuitView::SetImpliedVcc(float32 fImpliedVcc) { mfImpliedVcc = (fImpliedVcc > 0) ? fImpliedVcc : 0; }
void CIntegratedCircuitView::SetSecondImpliedVcc(float32 fImpliedVcc) { mfSecondImpliedVcc = (fImpliedVcc > 0) ? fImpliedVcc : 0; }
float32 CIntegratedCircuitView::GetSecondImpliedVcc(void) const { return mfSecondImpliedVcc; }
const char* CIntegratedCircuitView::GetSecondVccRail(void) const { return mszSecondVccRail.Text(); }
bool CIntegratedCircuitView::HasTwoSupplies(void) const { return false; }
bool CIntegratedCircuitView::HasPowerRails(void) const { return !mszVccRail.Empty(); }
const char* CIntegratedCircuitView::GetPartType(void) const { return NULL; }


//////////////////////////////////////////////////////////////////////////
//
// The part whose least times the chip's inputs need (FindPartTimes).
//
//////////////////////////////////////////////////////////////////////////
void CIntegratedCircuitView::AppendTimedPart(CChars* pszDest) { AppendPartName(pszDest); }
bool CIntegratedCircuitView::HasFamily(void) const { return true; }
const char* CIntegratedCircuitView::GetVccRail(void) const { return mszVccRail.Text(); }
const char* CIntegratedCircuitView::GetGndRail(void) const { return mszGndRail.Text(); }
float32 CIntegratedCircuitView::GetImpliedVcc(void) const { return mfImpliedVcc; }
CIntegratedCircuit* CIntegratedCircuitView::GetIntegratedCircuit(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation) { return (CIntegratedCircuit*)GetComponent(pcViewPath, pcCircuitSimulation); }


//////////////////////////////////////////////////////////////////////////
//
// Its family, a choice of the families there are, as Logicim's
// FamilyPropertyEditor; the family it has is a choice even if it isn't
// there.
//
//////////////////////////////////////////////////////////////////////////
void CIntegratedCircuitView::AddFamilyProperty(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	CArrayChars		aszFamilies;
	size			i;

	aszFamilies.Init();
	for (i = 0; i < psContext->pcFamilies->NumFamilies(); i++)
	{
		aszFamilies.Add(psContext->pcFamilies->GetFamily(i)->GetFamily());
	}
	if (!aszFamilies.Contains(mszFamily.Text()))
	{
		aszFamilies.Add(mszFamily.Text());
	}
	pcProperties->AddChoice("family", &aszFamilies, mszFamily.Text());
	aszFamilies.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// Its family, unless it's a chip of none (HasFamily), and whether its power
// ports are explicit, as Logicim's StandardIntegratedCircuitProperties, and
// its power rails if it has them.
//
//////////////////////////////////////////////////////////////////////////
void CIntegratedCircuitView::AddPowerProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	if (HasFamily())
	{
		AddFamilyProperty(pcProperties, psContext);
	}
	pcProperties->AddBoolean("explicitPowerPorts", mbExplicitPowerPorts);
	pcProperties->AddFloat("impliedVCC", "V", mfImpliedVcc, 0.0, 100.0);
	if (HasTwoSupplies())
	{
		pcProperties->AddFloat("impliedVCCB", "V", mfSecondImpliedVcc, 0.0, 100.0);
	}
	if (HasPowerRails())
	{
		pcProperties->AddText("vccRail", mszVccRail.Text());
		pcProperties->AddText("gndRail", mszGndRail.Text());
		if (HasTwoSupplies())
		{
			pcProperties->AddText("vccBRail", mszSecondVccRail.Text());
		}
	}
}
