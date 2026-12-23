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
#ifndef __KICAD_SCHEM_DRIVER_CHECK_H__
#define __KICAD_SCHEM_DRIVER_CHECK_H__
#include "BaseLib/ArrayTemplate.h"
#include "BaseLib/UnionFind.h"
#include "KicadSchemDesign.h"
#include "KicadSchemFaults.h"
#include "KicadSchemSupplyCheck.h"


//What a chip's pin does to its net.
enum EKicadSchemDrive
{
	KSDR_Nothing,  //A supply, a pin joined to nothing in the chip, or an output that is tied off.
	KSDR_Input,  //It needs driving.
	KSDR_Sometimes,  //It can drive the net, or nothing says that it can't.
	KSDR_Always,  //An output that is never off.
};


//What a net is held at by a supply, itself or through resistors with nothing else to drive it.
enum EKicadSchemTie
{
	KST_None,
	KST_Low,
	KST_High,
};


//A resistor, or one of a network's: the nets of its two ends.
struct SKicadSchemDriveResistor
{
	size	auiNets[2];
};


struct SKicadSchemDrivePin
{
	SKicadSchemDesignPin*	psPin;
	EKicadSchemDrive		eDrive;
};


//Which chips' pins drive each net of a design: an input that nothing can ever drive or pull, and outputs that are always
//on and joined, or on a supply.  A pin is what its symbol says it is (its type), but one whose enable is tied (~{OE},
//~{1OE} for the pins 1Y0..., ~{CE} of a memory) is always on or always off, and a transceiver's pins with its DIR tied
//(1DIR for 1A0... and 1B0...) are the inputs and outputs it then has: a high DIR is A to B.
//
//A net on a connector to what isn't known may be driven there, so its inputs aren't told of.  A switch, a transistor, a
//diode or a resistor passes on what drives its other side.
class CKicadSchemDriverCheck
{
protected:
	CKicadSchemDesign*						mpcDesign;
	CKicadSchemSupplyCheck*					mpcSupplies;
	CKicadSchemFaults*						mpcFaults;
	CArrayTemplate<SKicadSchemDrivePin>		masPins;  //The chips', each chip's together.
	CArrayTemplate<SKicadSchemDriveResistor>	masResistors;
	CArrayTemplate<EKicadSchemTie>			maeTies;  //Each net's.

public:
	void			Init(CKicadSchemDesign* pcDesign, CKicadSchemSupplyCheck* pcSupplies, CKicadSchemFaults* pcFaults);
	void			Kill(void);
	void			Check(void);

protected:
	void				FindPins(void);
	void				FindResistors(void);
	void				FindTies(void);
	void				FindTiesByResistors(void);
	void				FindControls(void);
	EKicadSchemDrive	GetControlled(size uiPin, size uiFirst, size uiNumPins);
	EKicadSchemTie		GetTie(size uiPin);
	bool				IsHeldTheSame(size uiPin);
	void				CheckInputs(void);
	void				CheckOutputs(void);
	void				CheckOutput(size uiPin, SKicadSchemDesignPin** ppsFirst);
};


#endif // __KICAD_SCHEM_DRIVER_CHECK_H__

