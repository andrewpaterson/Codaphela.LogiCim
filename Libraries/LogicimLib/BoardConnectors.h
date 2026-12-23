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
#ifndef __BOARD_CONNECTORS_H__
#define __BOARD_CONNECTORS_H__
#include "BaseLib/Chars.h"
#include "BaseLib/ArrayChars.h"
#include "BaseLib/ArrayTemplate.h"


class CPinView;
class CCircuitView;
class CCircuitInstanceView;


//A pin of a board's connector, by its number ("A12").  pcPin is what it's joined to in the board: the board's own pin, or
//a pin of the socket pcSocket on it.  It's NULL for one that is on a supply, or on nothing.
struct SConnectorPin
{
	CChars					szNumber;
	CPinView*				pcPin;
	CCircuitInstanceView*	pcSocket;

	void	Init(const char* szPinNumber, CPinView* pcCircuitPin, CCircuitInstanceView* pcOnSocket);
	void	Kill(void);
};


typedef CArrayTemplate<SConnectorPin>	CArrayConnectorPin;


//What another board plugs into, on a board: the connectors it was converted with (see SCircuitSource), whose pins are the
//board's own, and the sockets on it, each an instance of a subcircuit that is only pins, named by their numbers.  A
//socket's pins aren't the board's, so a mainboard isn't an instance with every line of every socket around it.
void	GetBoardConnectors(CCircuitView* pcBoard, CArrayChars* paszNames);
bool	GetConnectorPins(CCircuitView* pcBoard, const char* szConnector, CArrayConnectorPin* pasPins);
void	KillConnectorPins(CArrayConnectorPin* pasPins);
bool	IsSocket(CCircuitView* pcCircuit);


#endif // __BOARD_CONNECTORS_H__

