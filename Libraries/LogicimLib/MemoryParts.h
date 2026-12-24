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
#ifndef __MEMORY_PARTS_H__
#define __MEMORY_PARTS_H__
#include "BaseLib/PrimitiveTypes.h"
#include "MicroprocessorLib/MemoryChip.h"


//A real memory in one of its speeds, "SST39VF010-70": what it is ("128K x 8 Flash"), its size and its datasheet's times
//in nanoseconds (see SMemoryChipTimes and SMemoryWriteTimes).  szLevels is the Part its own input and output levels are
//under in PropagationTimes.csv.
struct SMemoryPart
{
	const char*			szPartNumber;
	const char*			szDescription;
	bool				bFlash;
	int					iAddressBits;
	float64				fAddressAccess;
	float64				fChipEnableAccess;
	float64				fOutputEnableAccess;
	float64				fChipDisable;
	float64				fOutputDisable;
	float64				fWriteDisable;
	SMemoryWriteTimes	sWrite;
	const char*			szLevels;
};


size			NumMemoryParts(void);
SMemoryPart*	GetMemoryPart(size uiIndex);
SMemoryPart*	FindMemoryPart(const char* szPartNumber);


#endif // __MEMORY_PARTS_H__

