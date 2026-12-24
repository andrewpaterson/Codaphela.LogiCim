/** ---------------- COPYRIGHT NOTICE, DISCLAIMER, and LICENSE ------------- **

Copyright (c) 2026 Andrew Paterson

This file is part of The Codaphela Project: Codaphela KicadImporterLib

Codaphela KicadImporterLib is free software: you can redistribute it and/or modify
it under the terms of the GNU Lesser General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Codaphela KicadImporterLib is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU Lesser General Public License for more details.

You should have received a copy of the GNU Lesser General Public License
along with Codaphela KicadImporterLib.  If not, see <http://www.gnu.org/licenses/>.

** ------------------------------------------------------------------------ **/
#ifndef __KICAD_SCHEM_LEVEL_CHECK_H__
#define __KICAD_SCHEM_LEVEL_CHECK_H__
#include "KicadSchemDriverCheck.h"
#include "KicadSchemFaults.h"
#include "KicadSchemSupplyCheck.h"


class CFamilyVoltageConfiguration;
class CFamilyVoltageConfigurationStore;
struct SPartDatasheet;


//A high of a net and what gives it: an output, or a supply or a pull-up if psPin is NULL.  NaN if nothing does.
struct SKicadSchemHigh
{
	float32					fVoltage;
	SKicadSchemDesignPin*	psPin;
	bool					bPull;
};


//A net's highs: the lowest that one of its outputs is sure to give, and the highest that anything may.
struct SKicadSchemLevels
{
	SKicadSchemHigh	sLeast;
	SKicadSchemHigh	sMost;
	SKicadSchemHigh	sPull;  //The lowest of its pull-ups', which is its high if nothing else drives it.
	bool			bOutside;  //Something that isn't known may drive it: what's on a connector, or a transistor or a switch.
};


//A chip, its pins together in the driver check's.
struct SKicadSchemLevelChip
{
	size							uiFirst;
	size							uiNumPins;
	const SPartDatasheet*			psDatasheet;  //NULL if there's none.
	CFamilyVoltageConfiguration*	pcFamily;  //A 74 series part's, NULL for others.
	bool							bSwitch;  //A bus switch's data pins drive nothing, and pass no more than its family's high.
	bool							bTransceiver;  //It has A and B pins that are bits.
	float32							fSupply;  //NaN if it isn't known.
	float32							fOtherSupply;  //A level translator's second, its B pins'.
};


//The voltages of a design's supplies and highs against its chips' datasheets: a supply that's outside what the part
//works at, a high that is too low for an input to be sure of, or that is more than the input may have, and a pull-up to a
//supply that is less than its net's high, which feeds the supply through it.  An output's high is its family's or its
//datasheet's at its supply; a net tied to a supply or pulled up to one has the supply's.  Bus switches and small series
//resistors pass highs on.
//
//A part with no datasheet is checked by its family's levels, if it's a 74 series part, and a net that's driven from
//outside the design, or by a part neither says anything of, by what else is on it.
class CKicadSchemLevelCheck
{
protected:
	CKicadSchemDesign*						mpcDesign;
	CKicadSchemSupplyCheck*					mpcSupplies;
	CKicadSchemDriverCheck*					mpcDrivers;
	CFamilyVoltageConfigurationStore*		mpcFamilies;
	CKicadSchemFaults*						mpcFaults;
	CArrayTemplate<SKicadSchemLevelChip>	masChips;
	CArrayTemplate<SKicadSchemLevels>		masLevels;  //Each net's.

public:
	void	Init(CKicadSchemDesign* pcDesign, CKicadSchemSupplyCheck* pcSupplies, CKicadSchemDriverCheck* pcDrivers, CFamilyVoltageConfigurationStore* pcFamilies, CKicadSchemFaults* pcFaults);
	void	Kill(void);
	void	Check(void);

protected:
	void	FindChips(void);
	void	FindChip(SKicadSchemLevelChip* psChip);
	void	FindSupplyLevels(void);
	void	FindPullUps(void);
	bool	IsPullUp(SKicadSchemDesignResistor* psResistor, size uiEnd);
	void	FindOutputLevels(SKicadSchemLevelChip* psChip);
	bool	FollowLevels(void);
	bool	FollowSwitch(SKicadSchemLevelChip* psChip);
	float32	GetSupply(SKicadSchemLevelChip* psChip, SKicadSchemDesignPin* psPin);
	SKicadSchemDrivePin*	GetPin(SKicadSchemLevelChip* psChip, size uiIndex, float32* pfSupply);
	bool	IsOtherSide(SKicadSchemLevelChip* psChip, SKicadSchemDesignPin* psPin, char* pcSide);
	bool	IsOutput(SKicadSchemLevelChip* psChip, SKicadSchemDrivePin* psDrive);
	bool	IsInput(SKicadSchemLevelChip* psChip, SKicadSchemDrivePin* psDrive);

	void	CheckSupplies(SKicadSchemLevelChip* psChip);
	void	CheckLows(SKicadSchemLevelChip* psChip);
	void	CheckHighs(SKicadSchemLevelChip* psChip);
	void	CheckPullUps(void);
	void	AddPullUpFault(SKicadSchemDesignResistor* psResistor, size uiEnd, size uiNumEnds);
	void	AppendHigh(SKicadSchemHigh* psHigh, size uiFromPlace, size uiNumPins, CChars* pszText);
	void	AddFault(EKicadSchemFault eFault, SKicadSchemDesignPin* psPin, const char* szNeeds, float32 fNeeds, const char* szAfter, SKicadSchemHigh* psHigh, size uiNumPins);
};


#endif // __KICAD_SCHEM_LEVEL_CHECK_H__

