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
#ifndef __INTEGRATED_CIRCUIT_VIEW_H__
#define __INTEGRATED_CIRCUIT_VIEW_H__
#include "MicroprocessorLib/FamilyVoltageConfiguration.h"
#include "ComponentView.h"


class CIntegratedCircuit;


#define PORT_LABEL_FONT_SIZE	10.0


//A port view for CreateLabelledPortViews, as Logicim's PortViewCreator.  szName is the port's name (with " n" after it
//for each of iPortCount ports) and szText its label.
struct SPortViewCreator
{
	const char*	szText;
	const char*	szName;
	int			iPortCount;
	bool		bClock;
	bool		bInverted;
};


//A view of an integrated circuit of a logic family, as Logicim's IntegratedCircuitView and
//StandardIntegratedCircuitView.  Unless its power ports are explicit the IC is powered by its own supply at its
//implied Vcc, if it has one, otherwise the family's default (TTL) voltage, when it's made.  A KiCad import gives the
//ICs a voltage regulator powers its voltage.  Explicit power ports are drawn as a VCC port on the left of the
//bounding box and a GND port on the right, each with a grid unit of line to the shapes.
//
//An IC can have power rails instead of its own supply (SetPowerRails): its power ports stay hidden and join the nets
//of the rails' names, as tunnels of those names would (see CPortView::SetHidden), so it is powered by the rail's
//supply and ramps, switches and drops with it.  A KiCad import gives each IC the nets its power pins are on.
//
//An output can have a series resistor (AddSeriesResistor), which the circuit has as a wire: it's what else drives the net
//that then wins (see CLogicPort::SetSeriesResistance).  A KiCad import gives it one that is large enough to matter.
//
//An IC with two supplies (HasTwoSupplies), a 74LVC4245, has a second implied Vcc, a second rail and a second power
//port for its VCC(B).
//What every IC is saved with: its placement and its family.  The strings point into the tag they were read from.
struct SIntegratedCircuitXML
{
	int32		x;
	int32		y;
	ERotation	eRotation;
	char*		szName;
	char*		szFamily;
	bool		bExplicitPowerPorts;
};


class CIntegratedCircuitView : public CComponentView
{
CONSTRUCTABLE(CIntegratedCircuitView);
protected:
	CChars		mszFamily;
	bool		mbExplicitPowerPorts;
	float32		mfImpliedVcc;  //Volts of the IC's own supply.  0 for the family's default.
	CChars		mszVccRail;  //Empty for its own supply.
	CChars		mszGndRail;
	float32		mfSecondImpliedVcc;  //As mfImpliedVcc and mszVccRail, for the second supply of an IC with two.
	CChars		mszSecondVccRail;
	CChars		mszSeriesResistors;  //Of its outputs, in ohms, "Q0=220,Q1=220".

public:
			void					Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts);
	virtual void					Kill(void);

	virtual CCircuitComponent*		CreateComponent(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation, CFamilyVoltageConfigurationStore* pcFamilies);
	virtual CComponentStateXML*		GetComponentStateXML(void) const;
	virtual CIntegratedCircuitView*	GetIntegratedCircuitView(void);
	virtual CIntegratedCircuit*		CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily) =0;

			const char*				GetFamily(void) const;
	virtual const char*				GetPartType(void) const;
	virtual void					AppendTimedPart(CChars* pszDest);
	virtual bool					HasFamily(void) const;
			bool					IsExplicitPowerPorts(void) const;
			void					SetImpliedVcc(float32 fImpliedVcc);
			float32					GetImpliedVcc(void) const;
			void					SetPowerRails(const char* szVccRail, const char* szGndRail, const char* szSecondVccRail = NULL);
	virtual	bool					HasTwoSupplies(void) const;
			void					SetSecondImpliedVcc(float32 fImpliedVcc);
			float32					GetSecondImpliedVcc(void) const;
			const char*				GetSecondVccRail(void) const;
			bool					HasPowerRails(void) const;
			const char*				GetVccRail(void) const;
			const char*				GetGndRail(void) const;
			void					AddSeriesResistor(const char* szPortName, float32 fOhms);
	virtual void					CopySchematicSymbol(CComponentView* pcFrom);
	static	bool					LoadIntegratedCircuitXML(CMarkupTag* pcTag, SIntegratedCircuitXML* psIntegratedCircuit);
	virtual bool					LoadXML(CMarkupTag* pcTag);
	virtual bool					InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext);
	virtual bool					InitIntegratedCircuit(SIntegratedCircuitXML* psIntegratedCircuit);
	virtual bool					InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts);
	virtual bool					LoadXMLAfterInit(CMarkupTag* pcTag);
	virtual void					InitAfterProperties(CComponentProperties* pcProperties);
			CIntegratedCircuit*		GetIntegratedCircuit(CViewPath* pcViewPath, CCircuitSimulation* pcCircuitSimulation);

protected:
	virtual	void					SaveXMLAttributes(CXMLWriter* pcWriter);
	static	bool					LoadImpliedVcc(CMarkupTag* pcTag, const char* szName, float32* pfImpliedVcc);
	static	bool					LoadXMLFamily(CMarkupTag* pcTag, char** pszFamily, bool* pbExplicitPowerPorts);
			void					GetIntegratedCircuitProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SIntegratedCircuitXML* psIntegratedCircuit);
			void					AddFamilyProperty(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext);
			void					AddPowerProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext);
			void					CreatePowerPortViews(void);
			void					SetSeriesResistors(CIntegratedCircuit* pcIntegratedCircuit);
			void					CreateLabelledPortViews(SPortViewCreator* asLeft, size uiNumLeft, SPortViewCreator* asRight, size uiNumRight, int32 iLeftX, int32 iRightX, int32 iLeftStart, int32 iRightStart, int32 iStep);
			void					LabelPortView(CPortView* pcPortView, SPortViewCreator* psCreator, ERotation eInvertFacing);
			CPortView*				CreateLabelledPortView(SPortViewCreator* psCreator, int32 x, int32 y, ERotation eInvertFacing);
			size					AddDetail(float64 y, int32 iWidth, const char* szName, const char* szValue);
			bool					PowerImplicitly(CIntegratedCircuit* pcIntegratedCircuit, CFamilyVoltageConfiguration* pcFamily, CArrayCircuitComponentPtr* papcSupplies);
};


class CPort;
bool PowerPortsImplicitly(CSubcircuitSimulation* pcSimulation, CPort* pcCommon, CPort* pcGround, CFamilyVoltageConfiguration* pcFamily, CArrayCircuitComponentPtr* papcSupplies, float32 fVcc = 0);
void AddImplicitSupply(CSubcircuitSimulation* pcSimulation, CPort* pcPort, float32 fVoltage, CArrayCircuitComponentPtr* papcSupplies);


#endif // __INTEGRATED_CIRCUIT_VIEW_H__
