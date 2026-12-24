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
#ifndef __KICAD_SCHEM_NAME_CHECK_H__
#define __KICAD_SCHEM_NAME_CHECK_H__
#include "BaseLib/Chars.h"
#include "BaseLib/ArrayChars.h"
#include "BaseLib/ArrayTemplate.h"
#include "BaseLib/HashMapString.h"
#include "BaseLib/UnionFind.h"
#include "BaseLib/ArraySize.h"
#include "KicadSchemDesign.h"
#include "KicadSchemFaults.h"
#include "KicadSchemSupplyCheck.h"


//A net a schematic names as a bit of a bus: "~{AD3}" is bit 3 of "AD".
struct SKicadSchemBusLabel
{
	size			uiGroup;  //The nets that carry the same bit (see mcCarried).
	size			uiBus;  //Its name's index in mcBuses.
	size			uiFirst;  //The first of the schematic's nets that is of the bus: its buses' order, whatever design it's in.
	int32			iBit;
	CKicadSchemNet*	pcNet;
	bool			bAlone;  //The group has no other bit of the bus.
};


//Two nets that a resistor or a chip carries one bit between, and its place.
struct SKicadSchemCarry
{
	size	auiNets[2];
	size	uiPlace;
	bool	bThrough;  //A latch or a multiplexer does, so they aren't always the same.
};


//A bit of one bus of a place that is a bit of another bus there, or of one of the place it's joined to.
struct SKicadSchemBusBit
{
	size			uiPlace;
	bool			bJoin;  //The second bus is the place uiThrough's.
	size			auiBuses[2];
	size			uiThrough;  //The place it goes through a latch or a multiplexer on; ARRAY_ELEMENT_NOT_FOUND for nets that carry the same bit.
	int32			aiBits[2];
	CKicadSchemNet*	apcNets[2];
};


//How the bits of one bus are those of another.
enum EKicadSchemBusOrder
{
	KSBO_Unknown,  //Too few of them, or a bit is several.
	KSBO_Straight,  //In order, from any bit.
	KSBO_Turned,  //All in the opposite order.
	KSBO_Swapped,  //In order but for some that are in each other's places.
};


//The bits of masBits, together there, that relate one bus to another.
struct SKicadSchemBusRelation
{
	size				uiFirst;
	size				uiNumBits;
	EKicadSchemBusOrder	eOrder;
	int32				iOffset;  //What most of the second bus's bits are from the first's.
	bool				bFault;
};


//A pin of a chip that carries a bit, by its name: "1A0" is 'A', group "1" and bit 0.
struct SKicadSchemCarryPin
{
	SKicadSchemDesignPin*	psPin;
	CChars					szGroup;
	char					cLetter;
	int32					iBit;  //-1 without one: "1Y".
};


//The names two boards give the pins that join them, which are a board's connector and the symbol it's drawn as, or two
//connectors plugged together.  A name that one side has on one pin and the other on another is a fault; names that only
//differ aren't.  So is a signal a board needs that the other side leaves open, and a ground of either side that the other
//leaves open while it joins the rest.
//
//A bus's bits are followed instead, as many boards have theirs turned round to suit the wiring, and turn them back.  The
//bits of a schematic's bus are followed through resistors, buffers, latches and multiplexers, on the boards joined to it
//too, to where they are the schematic's again.  If they're then in another order it's a fault.  Those that never come
//back are one only if the board they go to has another bus the right way round.
class CKicadSchemNameCheck
{
protected:
	CKicadSchemDesign*						mpcDesign;
	CKicadSchemSupplyCheck*					mpcSupplies;
	CKicadSchemFaults*						mpcFaults;
	CHashMapString<size>					mcBuses;
	CArrayTemplate<SKicadSchemCarry>		masCarries;
	CUnionFind								mcCarried;  //The nets that carry the same bit on the place whose bits are being found.
	CArrayTemplate<SKicadSchemBusLabel>		masLabels;  //Its nets', by group.
	CArraySize								mauiFirsts;  //Each of mcBuses' uiFirst there.
	CArrayTemplate<SKicadSchemBusBit>		masBits;  //Each relation's together.
	CArrayTemplate<SKicadSchemBusRelation>	masRelations;

public:
	void	Init(CKicadSchemDesign* pcDesign, CKicadSchemSupplyCheck* pcSupplies, CKicadSchemFaults* pcFaults);
	void	Kill(void);
	void	Check(void);

protected:
	bool				IsPlug(SKicadSchemJoin* psJoin);
	const char*			GetSignal(CKicadSchemNet* pcNet);
	bool				IsSupplyNet(size uiNet);

	void				CheckSignals(void);
	bool				CheckMoved(size uiFirst, size uiNumJoins, bool bSymbol);
	void				AddPlainName(const char* szName, bool bBuses, CArrayChars* paszNames);
	void				CheckOpen(size uiFirst, size uiNumJoins, SKicadSchemJoin* psJoin);
	bool				NeedsDriving(size uiNet);
	void				CheckGrounds(size uiFirst, size uiNumJoins);

	void				FollowBits(void);
	void				FollowChip(CArrayTemplate<SKicadSchemCarryPin>* pasPins);
	void				AddCarry(size uiNet1, size uiNet2, size uiPlace, bool bThrough);
	void				FindLabels(size uiPlace);
	bool				FindBusLabel(CKicadSchemNet* pcNet, SKicadSchemBusLabel* psLabel);
	size				FindLabel(size uiGroup);
	void				FindBits(size uiPlace);
	void				AddThroughBits(size uiPlace, SKicadSchemBusLabel* psLabel, size uiGroup, size uiThrough);
	void				AddBit(size uiPlace, SKicadSchemBusLabel* psLabel1, SKicadSchemBusLabel* psLabel2, size uiThrough, bool bJoin);
	void				FindJoinBits(void);
	size				GetPlaceThrough(size uiPlace, size uiChipPlace);
	void				FindRelations(void);
	void				FindOrder(SKicadSchemBusRelation* psRelation);
	bool				IsOutOfPlace(SKicadSchemBusRelation* psRelation, SKicadSchemBusBit* psBit);

	void				CheckBuses(void);
	SKicadSchemBusBit*	GetFirstBit(size uiRelation);
	bool				IsBetweenOutsides(SKicadSchemBusRelation* psRelation);
	bool				ReachesOut(SKicadSchemBusRelation* psRelation, size uiBus);
	bool				IsAloneTurned(SKicadSchemBusRelation* psRelation);
	void				AddOrderFault(SKicadSchemBusRelation* psRelation);
	bool				FindCarrier(SKicadSchemBusBit* psBit, SKicadSchemDesignPin* psPin);
};


#endif // __KICAD_SCHEM_NAME_CHECK_H__

