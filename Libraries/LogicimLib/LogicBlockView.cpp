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
#include "MicroprocessorLib/GroupPins.h"
#include "MicroprocessorLib/Register.h"
#include "MicroprocessorLib/BusBuffer.h"
#include "MicroprocessorLib/BusTransceiver.h"
#include "MicroprocessorLib/LatchedTransceiver.h"
#include "MicroprocessorLib/BusSwitch.h"
#include "MicroprocessorLib/UpDownCounter.h"
#include "MicroprocessorLib/RippleCounter.h"
#include "MicroprocessorLib/StorageRegister.h"
#include "MicroprocessorLib/Fifo.h"
#include "MicroprocessorLib/Multiplexer.h"
#include "MicroprocessorLib/Decoder.h"
#include "MicroprocessorLib/Adder.h"
#include "MicroprocessorLib/Comparator.h"
#include "MicroprocessorLib/Counter.h"
#include "MicroprocessorLib/FlipFlopArray.h"
#include "MicroprocessorLib/MemoryChip.h"
#include "MicroprocessorLib/LTC6903.h"
#include "ComponentProperties.h"
#include "CircuitTextMarkupParser.h"
#include "ComponentPlacement.h"
#include "LogicBlockView.h"


#define LOGIC_BLOCK_MAX_ROLES	8


//Each kind's element name and title.  The counters, shift register, FIFO, flip flops and register with a master reset are only parts' (see
//CLogic74PackageView): the generic counter and flip flop are CCounterView and CDTypeFlipFlopView.  A crystal driver is a
//part's too, and a memory, a serial oscillator, a processor, programmable logic and the peripherals after it only CMemoryView's,
//CLTC6903View's, CW65C816View's, CProgrammableLogicView's, CSDCardView's and CPeripheralView's.
struct SLogicBlockKind
{
	const char*		szXMLName;
	const char*		szTitle;
};


static SLogicBlockKind gasLogicBlockKinds[LBK_NumKinds] =
{
	{ "Register",			"Register" },
	{ "Latch",				"Latch" },
	{ "BusBuffer",			"Bus Buffer" },
	{ "BusTransceiver",		"Bus Transceiver" },
	{ "Multiplexer",		"Multiplexer" },
	{ "Decoder",			"Decoder" },
	{ "Adder",				"Adder" },
	{ "Comparator",			"Comparator" },
	{ NULL,					"Counter" },
	{ NULL,					"Flip Flops" },
	{ NULL,					"Register" },
	{ NULL,					"Latched Transceiver" },
	{ NULL,					"Memory" },
	{ NULL,					"Crystal Driver" },
	{ NULL,					"Oscillator" },
	{ NULL,					"Microprocessor" },
	{ NULL,					"Bus Switch" },
	{ NULL,					"Up Down Counter" },
	{ NULL,					"Ripple Counter" },
	{ NULL,					"Shift Register" },
	{ NULL,					"Counter" },
	{ NULL,					"FIFO" },
	{ NULL,					"Programmable Logic" },
	{ NULL,					"RS-232 Transceiver" },
	{ NULL,					"Real Time Clock" },
	{ NULL,					"Parallel Interface" },
	{ NULL,					"Serial Interface" },
	{ NULL,					"SDRAM" },
};


//////////////////////////////////////////////////////////////////////////
//
// A pin labelled as its port is named.
//
//////////////////////////////////////////////////////////////////////////
static void AddLogicBlockPin(CArrayLogicBlockPin* pasPins, const char* szLabel, const char* szPortName, bool bRight, int iRow, bool bInverted = false, bool bClock = false)
{
	SLogicBlockPin*		psPin;

	psPin = pasPins->Add();
	if (psPin == NULL)
	{
		return;
	}

	StrCpySafe(psPin->szLabel, szLabel, LOGIC_BLOCK_NAME_LENGTH);
	StrCpySafe(psPin->szPortName, szPortName, LOGIC_BLOCK_NAME_LENGTH);
	psPin->bRight = bRight;
	psPin->iRow = iRow;
	psPin->iBits = 1;
	psPin->bInverted = bInverted;
	psPin->bClock = bClock;
}


//A pin whose label is its port's name, as AddLogicBlockPin takes it.
struct SLogicBlockNamedPin
{
	const char*		szName;
	bool			bRight;
	int				iRow;
	bool			bInverted;
	bool			bClock;
};


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
static void AddLogicBlockPins(CArrayLogicBlockPin* pasPins, const SLogicBlockNamedPin* pasNamed, size uiNumPins)
{
	size	i;

	for (i = 0; i < uiNumPins; i++)
	{
		AddLogicBlockPin(pasPins, pasNamed[i].szName, pasNamed[i].szName, pasNamed[i].bRight, pasNamed[i].iRow, pasNamed[i].bInverted, pasNamed[i].bClock);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A pin of a group chip (see CGroupPins), labelled as its port is named.
//
//////////////////////////////////////////////////////////////////////////
static void AddLogicBlockGroupPin(CArrayLogicBlockPin* pasPins, int iGroup, int iGroups, const char* szName, int iBit, int iBits, bool bRight, int iRow, bool bInverted = false, bool bClock = false)
{
	CChars	sz;

	sz.Init();
	CPins::CalculateGroupPortName(&sz, iGroup, iGroups, szName, iBit, iBits);
	AddLogicBlockPin(pasPins, sz.Text(), sz.Text(), bRight, iRow, bInverted, bClock);
	sz.Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// The only group's outputs down the right from the top: a pin a bit, or one
// port if the block has buses.  Returns how many rows they take.
//
//////////////////////////////////////////////////////////////////////////
static int AddLogicBlockOutputs(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins)
{
	int		i;

	if (psParams->Has(LBF_Buses))
	{
		AddLogicBlockPin(pasPins, "Q", "Q", true, 0);
		pasPins->Tail()->iBits = psParams->iBits;
		return 1;
	}
	for (i = 0; i < psParams->iBits; i++)
	{
		AddLogicBlockGroupPin(pasPins, 0, 1, "Q", i, psParams->iBits, true, i);
	}
	return psParams->iBits;
}


//////////////////////////////////////////////////////////////////////////
//
// A group's bits on the left and those opposite them on the right, from
// iRow down: a pin a bit, or each side one port as wide as the group if the
// block has buses.  Returns how many rows they take.
//
//////////////////////////////////////////////////////////////////////////
static int AddLogicBlockGroupSides(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins, int iGroup, const char* szLeft, const char* szRight, int iRow, bool bInvertedRight = false)
{
	int		i;

	if (psParams->Has(LBF_Buses))
	{
		AddLogicBlockGroupPin(pasPins, iGroup, psParams->iGroups, szLeft, 0, 1, false, iRow);
		pasPins->Tail()->iBits = psParams->iBits;
		AddLogicBlockGroupPin(pasPins, iGroup, psParams->iGroups, szRight, 0, 1, true, iRow, bInvertedRight);
		pasPins->Tail()->iBits = psParams->iBits;
		return 1;
	}
	for (i = 0; i < psParams->iBits; i++)
	{
		AddLogicBlockGroupPin(pasPins, iGroup, psParams->iGroups, szLeft, i, psParams->iBits, false, iRow + i);
		AddLogicBlockGroupPin(pasPins, iGroup, psParams->iGroups, szRight, i, psParams->iBits, true, iRow + i, bInvertedRight);
	}
	return psParams->iBits;
}


//////////////////////////////////////////////////////////////////////////
//
// Each group's data in and out side by side, then its clock (or latch
// enable) and output enable (or master reset).
//
//////////////////////////////////////////////////////////////////////////
static void GetRegisterPins(SLogicBlockParams* psParams, bool bTransparent, bool bMasterReset, CArrayLogicBlockPin* pasPins)
{
	int		g;
	int		iRow;
	int		iRows;

	iRow = 0;
	for (g = 0; g < psParams->iGroups; g++)
	{
		iRows = AddLogicBlockGroupSides(psParams, pasPins, g, "D", "Q", iRow);
		AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, bTransparent ? "LE" : "CP", 0, 1, false, iRow + iRows + 1, false, !bTransparent);
		AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, bMasterReset ? "MR" : "OE", 0, 1, false, iRow + iRows + 2, true);
		iRow += iRows + 4;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Each group's inputs and outputs side by side, then its enables.
//
//////////////////////////////////////////////////////////////////////////
static void GetBusBufferPins(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins)
{
	int			g;
	int			i;
	int			iRow;
	int			iEnableRow;
	const char*	aszEnables[] = { "OE1", "OE2" };

	iRow = 0;
	for (g = 0; g < psParams->iGroups; g++)
	{
		iEnableRow = iRow + AddLogicBlockGroupSides(psParams, pasPins, g, "A", "Y", iRow, psParams->Has(LBF_Inverting)) + ((psParams->iBits > 1) ? 1 : 0);
		for (i = 0; i < psParams->iEnables; i++)
		{
			AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, (psParams->iEnables == 1) ? "OE" : aszEnables[i], 0, 1, false, iEnableRow + i, !psParams->Has(LBF_HighEnables));
		}
		iRow = iEnableRow + psParams->iEnables + 1;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Each group's enable with its A side below it down the left, and its B side
// down the right.
//
//////////////////////////////////////////////////////////////////////////
static void GetBusSwitchPins(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins)
{
	int		g;
	int		iRow;

	iRow = 0;
	for (g = 0; g < psParams->iGroups; g++)
	{
		AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, "OE", 0, 1, false, iRow, !psParams->Has(LBF_HighEnables));
		iRow += 1 + AddLogicBlockGroupSides(psParams, pasPins, g, "A", "B", iRow + 1) + 1;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Each group's A side down the left and its B side down the right, then its
// direction and output enable if it has one.
//
//////////////////////////////////////////////////////////////////////////
static void GetBusTransceiverPins(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins)
{
	int		g;
	int		iRow;

	iRow = 0;
	for (g = 0; g < psParams->iGroups; g++)
	{
		iRow += AddLogicBlockGroupSides(psParams, pasPins, g, "A", "B", iRow) + 1;
		AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, "DIR", 0, 1, false, iRow);
		if (psParams->iEnables > 0)
		{
			AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, "OE", 0, 1, false, iRow + 1, true);
		}
		iRow += 3;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The A side with its way's enables below it down the left, and the B side
// down the right with its own.
//
//////////////////////////////////////////////////////////////////////////
static void GetLatchedTransceiverPins(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins)
{
	const char*		aszEnables[] = { "CE", "LE", "OE" };
	int				i;
	int				iRow;
	CChars			szName;

	iRow = AddLogicBlockGroupSides(psParams, pasPins, 0, "A", "B", 0) + 1;
	for (i = 0; i < 3; i++)
	{
		szName.Init(aszEnables[i]);
		szName.Append("AB");
		AddLogicBlockPin(pasPins, szName.Text(), szName.Text(), false, iRow + i, true);
		szName.Kill();
		szName.Init(aszEnables[i]);
		szName.Append("BA");
		AddLogicBlockPin(pasPins, szName.Text(), szName.Text(), true, iRow + i, true);
		szName.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Each channel's inputs with its output opposite their middle, then its
// enable if it has its own, then the shared select bits and enable if it
// has one: labelled an output enable if the outputs stop driving.
//
//////////////////////////////////////////////////////////////////////////
static void GetMultiplexerPins(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins)
{
	int		g;
	int		i;
	int		iRow;
	int		iInputs;

	iInputs = 1 << psParams->iBits;
	iRow = 0;
	for (g = 0; g < psParams->iGroups; g++)
	{
		for (i = 0; i < iInputs; i++)
		{
			AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, "I", i, iInputs, false, iRow + i);
		}
		AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, "Y", 0, 1, true, iRow + (iInputs - 1) / 2);
		iRow += iInputs;
		if (psParams->Has(LBF_ChannelEnables))
		{
			AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, "E", 0, 1, false, iRow, true);
			iRow++;
		}
		iRow++;
	}
	for (i = 0; i < psParams->iBits; i++)
	{
		AddLogicBlockGroupPin(pasPins, 0, 1, "S", i, psParams->iBits, false, iRow + i);
	}
	if (!psParams->Has(LBF_ChannelEnables) && (psParams->iEnables > 0))
	{
		AddLogicBlockPin(pasPins, psParams->Has(LBF_DisabledHighImpedance) ? "OE" : "E", "E", false, iRow + psParams->iBits, true);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Each group's address bits then its enables down the left, and its
// active low outputs down the right.
//
//////////////////////////////////////////////////////////////////////////
static void GetDecoderPins(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins)
{
	int			g;
	int			i;
	int			iRow;
	int			iOutputs;
	int			iRows;
	const char*	aszEnables[] = { "E1", "E2", "E3" };

	iOutputs = 1 << psParams->iBits;
	iRow = 0;
	for (g = 0; g < psParams->iGroups; g++)
	{
		for (i = 0; i < psParams->iBits; i++)
		{
			AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, "A", i, psParams->iBits, false, iRow + i);
		}
		for (i = 0; i < psParams->iEnables; i++)
		{
			AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, (psParams->iEnables == 1) ? "E" : aszEnables[i], 0, 1, false, iRow + psParams->iBits + 1 + i, i < psParams->iLowEnables);
		}
		for (i = 0; i < iOutputs; i++)
		{
			AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, "Y", i, iOutputs, true, iRow + i, true);
		}
		iRows = psParams->iBits + 1 + psParams->iEnables;
		if (iOutputs > iRows)
		{
			iRows = iOutputs;
		}
		iRow += iRows + 1;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A then B down the left with the carry in below, and the sum down the
// right opposite A with the carry out opposite the carry in.  One based,
// as a 74LVC283's: "A1" up, "CIN", "S1" up and "COUT".
//
//////////////////////////////////////////////////////////////////////////
static void GetAdderPins(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins)
{
	int		i;
	CChars	szLabel;
	CChars	szPort;
	int		iBase;

	iBase = psParams->Has(LBF_OneBased) ? 1 : 0;
	for (i = 0; i < psParams->iBits; i++)
	{
		szPort.Init();
		CPins::CalculateGroupPortName(&szPort, 0, 1, "A", i, psParams->iBits);
		szLabel.Init("A");
		szLabel.Append(i + iBase);
		AddLogicBlockPin(pasPins, szLabel.Text(), szPort.Text(), false, i);
		szLabel.Kill();
		szPort.Kill();

		szPort.Init();
		CPins::CalculateGroupPortName(&szPort, 0, 1, "B", i, psParams->iBits);
		szLabel.Init("B");
		szLabel.Append(i + iBase);
		AddLogicBlockPin(pasPins, szLabel.Text(), szPort.Text(), false, psParams->iBits + 1 + i);
		szLabel.Kill();
		szPort.Kill();

		szPort.Init();
		CPins::CalculateGroupPortName(&szPort, 0, 1, "S", i, psParams->iBits);
		szLabel.Init("S");
		szLabel.Append(i + iBase);
		AddLogicBlockPin(pasPins, szLabel.Text(), szPort.Text(), true, i);
		szLabel.Kill();
		szPort.Kill();
	}
	AddLogicBlockPin(pasPins, psParams->Has(LBF_OneBased) ? "CIN" : "CI", "CI", false, 2 * psParams->iBits + 2);
	AddLogicBlockPin(pasPins, psParams->Has(LBF_OneBased) ? "COUT" : "CO", "CO", true, 2 * psParams->iBits + 2);
}


//////////////////////////////////////////////////////////////////////////
//
// P then Q down the left with the enable below, and P = Q out opposite
// the gap between them.
//
//////////////////////////////////////////////////////////////////////////
static void GetComparatorPins(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins)
{
	int		i;

	for (i = 0; i < psParams->iBits; i++)
	{
		AddLogicBlockGroupPin(pasPins, 0, 1, "P", i, psParams->iBits, false, i);
		AddLogicBlockGroupPin(pasPins, 0, 1, "Q", i, psParams->iBits, false, psParams->iBits + 1 + i);
	}
	AddLogicBlockPin(pasPins, "OE", "OE", false, 2 * psParams->iBits + 2, true);
	AddLogicBlockPin(pasPins, "P=Q", "EQ", true, psParams->iBits, true);
}


//////////////////////////////////////////////////////////////////////////
//
// A 74LVC161's pins on a counter's ports (see CCounterPins).
//
//////////////////////////////////////////////////////////////////////////
static void GetCounterPins(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins)
{
	int		i;
	CChars	szLabel;
	CChars	szPort;

	AddLogicBlockPin(pasPins, "MR", "Reset", false, 0, true);
	AddLogicBlockPin(pasPins, "CP", "Clock", false, 1, false, true);
	AddLogicBlockPin(pasPins, "PE", "Load", false, 2, true);
	AddLogicBlockPin(pasPins, "CEP", "Enable", false, 3);
	AddLogicBlockPin(pasPins, "CET", "Enable Terminal", false, 4);
	AddLogicBlockPin(pasPins, "TC", "Terminal Count", true, 4);
	for (i = 0; i < psParams->iBits; i++)
	{
		szLabel.Init("D");
		szLabel.Append(i);
		szPort.Init();
		CPins::CalculatePortName(&szPort, "Data", i, psParams->iBits);
		AddLogicBlockPin(pasPins, szLabel.Text(), szPort.Text(), false, 6 + i);
		szPort.Kill();
		szLabel.Kill();

		szLabel.Init("Q");
		szLabel.Append(i);
		szPort.Init();
		CPins::CalculatePortName(&szPort, "Count", i, psParams->iBits);
		AddLogicBlockPin(pasPins, szLabel.Text(), szPort.Text(), true, 6 + i);
		szPort.Kill();
		szLabel.Kill();
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A 74HCT193's: its controls and clocks, each clock's carry opposite it, then
// its data and count side by side.
//
//////////////////////////////////////////////////////////////////////////
static void GetUpDownCounterPins(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins)
{
	static const SLogicBlockNamedPin	asControls[] =
	{
		{ "MR",		false,	0,	false,	false },
		{ "PL",		false,	1,	true,	false },
		{ "CPU",	false,	2,	false,	true },
		{ "CPD",	false,	3,	false,	true },
		{ "TCU",	true,	2,	true,	false },
		{ "TCD",	true,	3,	true,	false },
	};

	AddLogicBlockPins(pasPins, asControls, sizeof(asControls) / sizeof(SLogicBlockNamedPin));
	AddLogicBlockGroupSides(psParams, pasPins, 0, "D", "Q", 5);
}


//////////////////////////////////////////////////////////////////////////
//
// A 74HCT4040's, which counts on its clock's falling edge.
//
//////////////////////////////////////////////////////////////////////////
static void GetRippleCounterPins(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins)
{
	AddLogicBlockPin(pasPins, "CP", "CP", false, 0, true, true);
	AddLogicBlockPin(pasPins, "MR", "MR", false, 1);
	AddLogicBlockOutputs(psParams, pasPins);
}


//////////////////////////////////////////////////////////////////////////
//
// A 74LVC595's, or a 74HC590's, named as each names them (see
// CStorageRegister::GetRoles).
//
//////////////////////////////////////////////////////////////////////////
static void GetStorageRegisterPins(SLogicBlockParams* psParams, bool bShift, CArrayLogicBlockPin* pasPins)
{
	SGroupPinRole	asRoles[LOGIC_BLOCK_MAX_ROLES];
	size			i;
	int				iRows;

	CStorageRegister::GetRoles(asRoles, psParams->iBits, bShift);
	for (i = 0; i < SGR_Output; i++)
	{
		AddLogicBlockPin(pasPins, asRoles[i].szName, asRoles[i].szName, false, (int)i + ((i >= SGR_StorageClock) ? 1 : 0),
			(i == SGR_Reset) || (i == SGR_OutputEnable) || ((i == SGR_Input) && !bShift), (i == SGR_InputClock) || (i == SGR_StorageClock));
	}
	iRows = AddLogicBlockOutputs(psParams, pasPins);
	AddLogicBlockPin(pasPins, asRoles[SGR_Last].szName, asRoles[SGR_Last].szName, true, iRows + 1, !bShift);
}


//////////////////////////////////////////////////////////////////////////
//
// A 74HCT40105's: its shifts, what each is ready for opposite it, then its
// data in and out side by side.
//
//////////////////////////////////////////////////////////////////////////
static void GetFifoPins(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins)
{
	static const SLogicBlockNamedPin	asControls[] =
	{
		{ "SI",		false,	0,	false,	false },
		{ "SO",		false,	1,	true,	false },
		{ "MR",		false,	2,	false,	false },
		{ "OE",		false,	3,	true,	false },
		{ "DIR",	true,	0,	false,	false },
		{ "DOR",	true,	1,	false,	false },
	};

	AddLogicBlockPins(pasPins, asControls, sizeof(asControls) / sizeof(SLogicBlockNamedPin));
	AddLogicBlockGroupSides(psParams, pasPins, 0, "D", "Q", 5);
}


//////////////////////////////////////////////////////////////////////////
//
// Each flip flop's set, data, clock and reset, and its Q and inverted Q
// opposite its data and clock; or only its data, clock and Q.
//
//////////////////////////////////////////////////////////////////////////
static void GetFlipFlopPins(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins)
{
	int		g;
	int		iRow;
	CChars	szLabel;
	CChars	szPort;

	iRow = 0;
	if (psParams->Has(LBF_ClockOnly))
	{
		for (g = 0; g < psParams->iGroups; g++)
		{
			AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, "D", 0, 1, false, iRow);
			AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, "CP", 0, 1, false, iRow + 1, false, true);
			AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, "Q", 0, 1, true, iRow);
			iRow += 3;
		}
		return;
	}

	for (g = 0; g < psParams->iGroups; g++)
	{
		AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, "SD", 0, 1, false, iRow, true);
		AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, "D", 0, 1, false, iRow + 1);
		AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, "CP", 0, 1, false, iRow + 2, false, true);
		AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, "RD", 0, 1, false, iRow + 3, true);
		AddLogicBlockGroupPin(pasPins, g, psParams->iGroups, "Q", 0, 1, true, iRow + 1);

		szLabel.Init();
		CPins::CalculateGroupPortName(&szLabel, g, psParams->iGroups, "Q", 0, 1);
		szPort.Init();
		CPins::CalculateGroupPortName(&szPort, g, psParams->iGroups, "QB", 0, 1);
		AddLogicBlockPin(pasPins, szLabel.Text(), szPort.Text(), true, iRow + 2, true);
		szPort.Kill();
		szLabel.Kill();
		iRow += 5;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The address down the left; the data down the right, then the active low
// chip, output and write enables.
//
//////////////////////////////////////////////////////////////////////////
static void GetMemoryPins(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins)
{
	int			i;
	int			iAddressPorts;
	int			iDataPorts;
	const char*	aszEnables[] = { "CE", "OE", "WE" };

	iAddressPorts = psParams->Has(LBF_Buses) ? 1 : psParams->iBits;
	for (i = 0; i < iAddressPorts; i++)
	{
		AddLogicBlockGroupPin(pasPins, 0, 1, "A", i, iAddressPorts, false, i);
	}
	pasPins->Tail()->iBits = psParams->iBits / iAddressPorts;
	iDataPorts = psParams->Has(LBF_Buses) ? 1 : MEMORY_CHIP_DATA_BITS;
	for (i = 0; i < iDataPorts; i++)
	{
		AddLogicBlockGroupPin(pasPins, 0, 1, "D", i, iDataPorts, true, i);
	}
	pasPins->Tail()->iBits = MEMORY_CHIP_DATA_BITS / iDataPorts;
	for (i = 0; i < 3; i++)
	{
		AddLogicBlockGroupPin(pasPins, 0, 1, aszEnables[i], 0, 1, true, iDataPorts + 1 + i, true);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// A 74LVC1GX04's: X2 is X1 inverted, unbuffered to drive a crystal, and Y is
// it back again.  It's a decoder of one bit, whose low output is the one
// picked.
//
//////////////////////////////////////////////////////////////////////////
static void GetCrystalDriverPins(CArrayLogicBlockPin* pasPins)
{
	AddLogicBlockPin(pasPins, "X1", "A", false, 0);
	AddLogicBlockPin(pasPins, "Y", "Y0", true, 0);
	AddLogicBlockPin(pasPins, "X2", "Y1", true, 1, true);
}


//////////////////////////////////////////////////////////////////////////
//
// An LTC6903's.
//
//////////////////////////////////////////////////////////////////////////
static void GetSerialOscillatorPins(CArrayLogicBlockPin* pasPins)
{
	AddLogicBlockPin(pasPins, "SDI", "SDI", false, 0);
	AddLogicBlockPin(pasPins, "SCK", "SCK", false, 1, false, true);
	AddLogicBlockPin(pasPins, "SEN", "SEN", false, 2, true);
	AddLogicBlockPin(pasPins, "OE", "OE", false, 3);
	AddLogicBlockPin(pasPins, "CLK", "CLK", true, 0);
	AddLogicBlockPin(pasPins, "CLK", "CLKB", true, 1, true);
}


//////////////////////////////////////////////////////////////////////////
//
// A bus of a W65C816's down its right from iRow: one port, or a pin for each
// bit with the highest at the top, as its pins are.  Returns the row after.
//
//////////////////////////////////////////////////////////////////////////
static int AddProcessorBus(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins, const char* szBus, const char* szBit, int iBits, int iRow)
{
	CChars	szPortName;
	CChars	szLabel;
	int		i;

	if (psParams->Has(LBF_Buses))
	{
		szPortName.Init(szBus);
		szPortName.Append(' ');
		AddLogicBlockPin(pasPins, szBus, szPortName.Text(), true, iRow);
		pasPins->Tail()->iBits = iBits;
		szPortName.Kill();
		return iRow + 1;
	}
	for (i = 0; i < iBits; i++)
	{
		szPortName.Init(szBus);
		szPortName.Append(' ');
		szPortName.Append(iBits - 1 - i);
		szLabel.Init(szBit);
		szLabel.Append(iBits - 1 - i);
		AddLogicBlockPin(pasPins, szLabel.Text(), szPortName.Text(), true, iRow + i);
		szLabel.Kill();
		szPortName.Kill();
	}
	return iRow + iBits;
}


//////////////////////////////////////////////////////////////////////////
//
// A W65C816's, as CW65C816View has them.
//
//////////////////////////////////////////////////////////////////////////
static void GetProcessorPins(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins)
{
	const char*	aszInputs[] = { "PHI2", "RESB", "NMIB", "IRQB", "ABORTB", "RDY", "BE" };
	const char*	aszOutputs[] = { "RWB", "VDA", "VPA", "VPB" };
	int			i;
	int			iRow;

	for (i = 0; i < 7; i++)
	{
		AddLogicBlockPin(pasPins, aszInputs[i], aszInputs[i], false, i, (i >= 1) && (i <= 4), i == 0);
	}
	for (i = 0; i < 4; i++)
	{
		AddLogicBlockPin(pasPins, aszOutputs[i], aszOutputs[i], true, i, i == 3);
	}
	iRow = AddProcessorBus(psParams, pasPins, "Address", "A", 16, 4);
	AddLogicBlockPin(pasPins, "MLB", "MLB", true, iRow, true);
	AddLogicBlockPin(pasPins, "E", "E", true, iRow + 1);
	AddLogicBlockPin(pasPins, "MX", "MX", true, iRow + 2);
	AddProcessorBus(psParams, pasPins, "Data", "D", 8, iRow + 3);
}


//One of a chip's roles (see SGroupPinRole) as its block has it: down its side from the top, a row's gap where szLabel is
//NULL.  A role of more than one bit is a pin for each, or one port if the block has buses.
struct SLogicBlockRolePin
{
	const char*		szLabel;
	const char*		szPort;
	int				iBits;
	bool			bRight;
	bool			bInverted;
	bool			bClock;
};


//////////////////////////////////////////////////////////////////////////
//
// A chip's roles, each side from its top.
//
//////////////////////////////////////////////////////////////////////////
static void AddLogicBlockRoles(SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins, const SLogicBlockRolePin* pasRoles, size uiNumRoles)
{
	const SLogicBlockRolePin*	psRole;
	size						i;
	int							iBit;
	int							iPorts;
	int							aiRows[2];
	int*						piRow;

	aiRows[0] = 0;
	aiRows[1] = 0;
	for (i = 0; i < uiNumRoles; i++)
	{
		psRole = &pasRoles[i];
		piRow = &aiRows[psRole->bRight ? 1 : 0];
		if (psRole->szLabel == NULL)
		{
			(*piRow)++;
			continue;
		}
		if (psRole->iBits == 1)
		{
			AddLogicBlockPin(pasPins, psRole->szLabel, psRole->szPort, psRole->bRight, *piRow, psRole->bInverted, psRole->bClock);
			(*piRow)++;
			continue;
		}
		iPorts = psParams->Has(LBF_Buses) ? 1 : psRole->iBits;
		for (iBit = 0; iBit < iPorts; iBit++)
		{
			AddLogicBlockGroupPin(pasPins, 0, 1, psRole->szPort, iBit, iPorts, psRole->bRight, *piRow);
			(*piRow)++;
		}
		pasPins->Tail()->iBits = psRole->iBits / iPorts;
	}
}


//An ATF16V8's, its pin 1 IN0.
static const SLogicBlockRolePin gasProgrammableLogicPins[] =
{
	{ "IN",		"IN",		10,	false,	false,	false },
	{ "IO",		"IO",		8,	true,	false,	false },
};

//A MAX232E's but for its charge pump's, which has no model.
static const SLogicBlockRolePin gasLineTransceiverPins[] =
{
	{ "TIN1",	"1TIN",		1,	false,	false,	false },
	{ "TIN2",	"2TIN",		1,	false,	false,	false },
	{ NULL,		NULL,		1,	false,	false,	false },
	{ "RIN1",	"1RIN",		1,	false,	false,	false },
	{ "RIN2",	"2RIN",		1,	false,	false,	false },
	{ "TOUT1",	"1TOUT",	1,	true,	true,	false },
	{ "TOUT2",	"2TOUT",	1,	true,	true,	false },
	{ NULL,		NULL,		1,	true,	false,	false },
	{ "ROUT1",	"1ROUT",	1,	true,	true,	false },
	{ "ROUT2",	"2ROUT",	1,	true,	true,	false },
};

//A BQ4802LY's but for its crystal's, its battery's and its watchdog's, which have no model.
static const SLogicBlockRolePin gasRealTimeClockPins[] =
{
	{ "CS",		"CS",		1,	false,	true,	false },
	{ "OE",		"OE",		1,	false,	true,	false },
	{ "WE",		"WE",		1,	false,	true,	false },
	{ "A",		"A",		4,	false,	false,	false },
	{ "CEIN",	"CEIN",		1,	false,	true,	false },
	{ "D",		"D",		8,	true,	false,	false },
	{ NULL,		NULL,		1,	true,	false,	false },
	{ "RST",	"RST",		1,	true,	true,	false },
	{ "INT",	"INT",		1,	true,	true,	false },
	{ "CEOUT",	"CEOUT",	1,	true,	true,	false },
};

//A W65C22S's.
static const SLogicBlockRolePin gasParallelInterfacePins[] =
{
	{ "PHI2",	"PHI2",		1,	false,	false,	true },
	{ "RESB",	"RESB",		1,	false,	true,	false },
	{ "RWB",	"RWB",		1,	false,	false,	false },
	{ "CS1",	"CS1",		1,	false,	false,	false },
	{ "CS2",	"CS2B",		1,	false,	true,	false },
	{ "RS",		"RS",		4,	false,	false,	false },
	{ NULL,		NULL,		1,	false,	false,	false },
	{ "D",		"D",		8,	false,	false,	false },
	{ "IRQB",	"IRQB",		1,	true,	true,	false },
	{ "PA",		"PA",		8,	true,	false,	false },
	{ "CA1",	"CA1",		1,	true,	false,	false },
	{ "CA2",	"CA2",		1,	true,	false,	false },
	{ "PB",		"PB",		8,	true,	false,	false },
	{ "CB1",	"CB1",		1,	true,	false,	false },
	{ "CB2",	"CB2",		1,	true,	false,	false },
};

//A TL16C550D's.
static const SLogicBlockRolePin gasSerialInterfacePins[] =
{
	{ "MR",			"MR",		1,	false,	false,	false },
	{ "ADS",		"ADS",		1,	false,	true,	false },
	{ "CS0",		"CS0",		1,	false,	false,	false },
	{ "CS1",		"CS1",		1,	false,	false,	false },
	{ "CS2",		"CS2",		1,	false,	true,	false },
	{ "A",			"A",		3,	false,	false,	false },
	{ "RD1",		"RD1",		1,	false,	true,	false },
	{ "RD2",		"RD2",		1,	false,	false,	false },
	{ "WR1",		"WR1",		1,	false,	true,	false },
	{ "WR2",		"WR2",		1,	false,	false,	false },
	{ "D",			"D",		8,	false,	false,	false },
	{ NULL,			NULL,		1,	false,	false,	false },
	{ "XIN",		"XIN",		1,	false,	false,	true },
	{ "RCLK",		"RCLK",		1,	false,	false,	true },
	{ "INTRPT",		"INTRPT",	1,	true,	false,	false },
	{ "OUT1",		"OUT1",		1,	true,	true,	false },
	{ "OUT2",		"OUT2",		1,	true,	true,	false },
	{ "TXRDY",		"TXRDY",	1,	true,	true,	false },
	{ "RXRDY",		"RXRDY",	1,	true,	true,	false },
	{ "DDIS",		"DDIS",		1,	true,	false,	false },
	{ NULL,			NULL,		1,	true,	false,	false },
	{ "SOUT",		"SOUT",		1,	true,	false,	false },
	{ "SIN",		"SIN",		1,	true,	false,	false },
	{ "RTS",		"RTS",		1,	true,	true,	false },
	{ "CTS",		"CTS",		1,	true,	true,	false },
	{ "DTR",		"DTR",		1,	true,	true,	false },
	{ "DSR",		"DSR",		1,	true,	true,	false },
	{ "RI",			"RI",		1,	true,	true,	false },
	{ "DCD",		"DCD",		1,	true,	true,	false },
	{ NULL,			NULL,		1,	true,	false,	false },
	{ "XOUT",		"XOUT",		1,	true,	true,	false },
	{ "BAUDOUT",	"BAUDOUT",	1,	true,	true,	false },
};

//An AS4C32M8SA's.
static const SLogicBlockRolePin gasSynchronousMemoryPins[] =
{
	{ "CLK",	"CLK",		1,	false,	false,	true },
	{ "CKE",	"CKE",		1,	false,	false,	false },
	{ "CS",		"CS",		1,	false,	true,	false },
	{ "RAS",	"RAS",		1,	false,	true,	false },
	{ "CAS",	"CAS",		1,	false,	true,	false },
	{ "WE",		"WE",		1,	false,	true,	false },
	{ "DQM",	"DQM",		1,	false,	false,	false },
	{ "BA",		"BA",		2,	false,	false,	false },
	{ "A",		"A",		13,	false,	false,	false },
	{ "D",		"D",		8,	true,	false,	false },
};

//An SD card's.
static const SLogicBlockRolePin gasSDCardPins[] =
{
	{ "CLK",	"CLK",		1,	false,	false,	true },
	{ "CMD",	"CMD",		1,	false,	false,	false },
	{ "DAT",	"DAT",		4,	true,	false,	false },
};


//////////////////////////////////////////////////////////////////////////
//
// The pins a block of the kind has, labelled and on its chip's ports.
//
//////////////////////////////////////////////////////////////////////////
void CLogicBlockView::GetPins(ELogicBlockKind eKind, SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins)
{
	switch (eKind)
	{
	case LBK_Register:			GetRegisterPins(psParams, false, false, pasPins);	break;
	case LBK_Latch:				GetRegisterPins(psParams, true, false, pasPins);	break;
	case LBK_BusBuffer:			GetBusBufferPins(psParams, pasPins);			break;
	case LBK_BusTransceiver:	GetBusTransceiverPins(psParams, pasPins);	break;
	case LBK_Multiplexer:		GetMultiplexerPins(psParams, pasPins);		break;
	case LBK_Decoder:			GetDecoderPins(psParams, pasPins);			break;
	case LBK_Adder:				GetAdderPins(psParams, pasPins);			break;
	case LBK_Comparator:		GetComparatorPins(psParams, pasPins);		break;
	case LBK_Counter:			GetCounterPins(psParams, pasPins);			break;
	case LBK_FlipFlops:			GetFlipFlopPins(psParams, pasPins);			break;
	case LBK_ResetRegister:		GetRegisterPins(psParams, false, true, pasPins);	break;
	case LBK_LatchedTransceiver:	GetLatchedTransceiverPins(psParams, pasPins);	break;
	case LBK_Memory:			GetMemoryPins(psParams, pasPins);			break;
	case LBK_CrystalDriver:		GetCrystalDriverPins(pasPins);				break;
	case LBK_SerialOscillator:	GetSerialOscillatorPins(pasPins);			break;
	case LBK_Processor:			GetProcessorPins(psParams, pasPins);		break;
	case LBK_BusSwitch:			GetBusSwitchPins(psParams, pasPins);		break;
	case LBK_UpDownCounter:		GetUpDownCounterPins(psParams, pasPins);	break;
	case LBK_RippleCounter:		GetRippleCounterPins(psParams, pasPins);	break;
	case LBK_ShiftRegister:		GetStorageRegisterPins(psParams, true, pasPins);	break;
	case LBK_RegisteredCounter:	GetStorageRegisterPins(psParams, false, pasPins);	break;
	case LBK_Fifo:				GetFifoPins(psParams, pasPins);				break;
	case LBK_ProgrammableLogic:	AddLogicBlockRoles(psParams, pasPins, gasProgrammableLogicPins, sizeof(gasProgrammableLogicPins) / sizeof(SLogicBlockRolePin));	break;
	case LBK_LineTransceiver:	AddLogicBlockRoles(psParams, pasPins, gasLineTransceiverPins, sizeof(gasLineTransceiverPins) / sizeof(SLogicBlockRolePin));	break;
	case LBK_RealTimeClock:	AddLogicBlockRoles(psParams, pasPins, gasRealTimeClockPins, sizeof(gasRealTimeClockPins) / sizeof(SLogicBlockRolePin));	break;
	case LBK_ParallelInterface:	AddLogicBlockRoles(psParams, pasPins, gasParallelInterfacePins, sizeof(gasParallelInterfacePins) / sizeof(SLogicBlockRolePin));	break;
	case LBK_SerialInterface:	AddLogicBlockRoles(psParams, pasPins, gasSerialInterfacePins, sizeof(gasSerialInterfacePins) / sizeof(SLogicBlockRolePin));	break;
	case LBK_SynchronousMemory:	AddLogicBlockRoles(psParams, pasPins, gasSynchronousMemoryPins, sizeof(gasSynchronousMemoryPins) / sizeof(SLogicBlockRolePin));	break;
	case LBK_SDCard:			AddLogicBlockRoles(psParams, pasPins, gasSDCardPins, sizeof(gasSDCardPins) / sizeof(SLogicBlockRolePin));	break;
	default:					break;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The generic chip of the kind and size, with its pins.  A memory isn't
// made here: it needs its part's times (see CMemoryView).
//
//////////////////////////////////////////////////////////////////////////
CIntegratedCircuit* CLogicBlockView::CreateChip(ELogicBlockKind eKind, SLogicBlockParams* psParams, CSubcircuitSimulation* pcSimulation, const char* szName, CFamilyVoltageConfiguration* pcFamily)
{
	SGroupPinRole	asRoles[LOGIC_BLOCK_MAX_ROLES];
	size			uiRoles;
	CBusTransceiver*	pcTransceiver;
	CBusSwitch*		pcSwitch;

	switch (eKind)
	{
	case LBK_Register:
	case LBK_Latch:
	case LBK_ResetRegister:
		uiRoles = CRegister::GetRoles(asRoles, psParams->iBits, eKind == LBK_Latch, eKind == LBK_ResetRegister);
		return &OTMalloc<CRegister>(pcSimulation, szName, OTMalloc<CGroupPins>((size)psParams->iGroups, asRoles, uiRoles, pcFamily), eKind == LBK_Latch, eKind == LBK_ResetRegister);
	case LBK_BusBuffer:
		uiRoles = CBusBuffer::GetRoles(asRoles, psParams->iBits, psParams->iEnables);
		return &OTMalloc<CBusBuffer>(pcSimulation, szName, OTMalloc<CGroupPins>((size)psParams->iGroups, asRoles, uiRoles, pcFamily), psParams->Has(LBF_Inverting), psParams->Has(LBF_HighEnables));
	case LBK_BusTransceiver:
		uiRoles = CBusTransceiver::GetRoles(asRoles, psParams->iBits, psParams->iEnables > 0);
		pcTransceiver = &OTMalloc<CBusTransceiver>(pcSimulation, szName, OTMalloc<CGroupPins>((size)psParams->iGroups, asRoles, uiRoles, pcFamily));
		if (psParams->Has(LBF_TwoSupplies))
		{
			pcTransceiver->GetGroupPins()->UseSecondVcc(BTR_B);
		}
		return pcTransceiver;
	case LBK_LatchedTransceiver:
		uiRoles = CLatchedTransceiver::GetRoles(asRoles, psParams->iBits);
		return &OTMalloc<CLatchedTransceiver>(pcSimulation, szName, OTMalloc<CGroupPins>((size)1, asRoles, uiRoles, pcFamily));
	case LBK_BusSwitch:
		uiRoles = CBusSwitch::GetRoles(asRoles, psParams->iBits, 0, true);
		pcSwitch = &OTMalloc<CBusSwitch>(pcSimulation, szName, OTMalloc<CGroupPins>((size)psParams->iGroups, asRoles, uiRoles, pcFamily), false, psParams->Has(LBF_HighEnables), psParams->Has(LBF_Translator));
		if (psParams->Has(LBF_TwoSupplies))
		{
			pcSwitch->GetGroupPins()->UseSecondVcc(BSR_B);
		}
		return pcSwitch;
	case LBK_Multiplexer:
		if (psParams->Has(LBF_BusSwitch))
		{
			uiRoles = CBusSwitch::GetRoles(asRoles, 1, psParams->iBits, psParams->Has(LBF_ChannelEnables));
			return &OTMalloc<CBusSwitch>(pcSimulation, szName, OTMalloc<CGroupPins>((size)psParams->iGroups, asRoles, uiRoles, pcFamily), true);
		}
		uiRoles = CMultiplexer::GetRoles(asRoles, psParams->iBits, psParams->Has(LBF_ChannelEnables), psParams->iEnables > 0);
		return &OTMalloc<CMultiplexer>(pcSimulation, szName, OTMalloc<CGroupPins>((size)psParams->iGroups, asRoles, uiRoles, pcFamily), psParams->Has(LBF_DisabledHighImpedance), psParams->Has(LBF_Inverting));
	case LBK_Decoder:
		uiRoles = CDecoder::GetRoles(asRoles, psParams->iBits, psParams->iEnables);
		return &OTMalloc<CDecoder>(pcSimulation, szName, OTMalloc<CGroupPins>((size)psParams->iGroups, asRoles, uiRoles, pcFamily), (size)psParams->iLowEnables);
	case LBK_CrystalDriver:
		uiRoles = CDecoder::GetRoles(asRoles, 1, 0);
		return &OTMalloc<CDecoder>(pcSimulation, szName, OTMalloc<CGroupPins>((size)1, asRoles, uiRoles, pcFamily), (size)0);
	case LBK_Adder:
		uiRoles = CAdder::GetRoles(asRoles, psParams->iBits);
		return &OTMalloc<CAdder>(pcSimulation, szName, OTMalloc<CGroupPins>((size)1, asRoles, uiRoles, pcFamily));
	case LBK_Comparator:
		uiRoles = CComparator::GetRoles(asRoles, psParams->iBits);
		return &OTMalloc<CComparator>(pcSimulation, szName, OTMalloc<CGroupPins>((size)1, asRoles, uiRoles, pcFamily));
	case LBK_Counter:
		return &OTMalloc<CCounter>(pcSimulation, szName, OTMalloc<CCounterPins>(pcFamily, (size)psParams->iBits), (size)psParams->iBits, (uint32)((1LL << psParams->iBits) - 1), psParams->Has(LBF_SynchronousLoad), psParams->Has(LBF_SynchronousReset));
	case LBK_UpDownCounter:
		uiRoles = CUpDownCounter::GetRoles(asRoles, psParams->iBits);
		return &OTMalloc<CUpDownCounter>(pcSimulation, szName, OTMalloc<CGroupPins>((size)1, asRoles, uiRoles, pcFamily));
	case LBK_RippleCounter:
		uiRoles = CRippleCounter::GetRoles(asRoles, psParams->iBits);
		return &OTMalloc<CRippleCounter>(pcSimulation, szName, OTMalloc<CGroupPins>((size)1, asRoles, uiRoles, pcFamily));
	case LBK_ShiftRegister:
	case LBK_RegisteredCounter:
		uiRoles = CStorageRegister::GetRoles(asRoles, psParams->iBits, eKind == LBK_ShiftRegister);
		return &OTMalloc<CStorageRegister>(pcSimulation, szName, OTMalloc<CGroupPins>((size)1, asRoles, uiRoles, pcFamily), eKind == LBK_ShiftRegister);
	case LBK_Fifo:
		uiRoles = CFifo::GetRoles(asRoles, psParams->iBits);
		return &OTMalloc<CFifo>(pcSimulation, szName, OTMalloc<CGroupPins>((size)1, asRoles, uiRoles, pcFamily));
	case LBK_FlipFlops:
		uiRoles = CFlipFlopArray::GetRoles(asRoles, psParams->Has(LBF_ClockOnly));
		return &OTMalloc<CFlipFlopArray>(pcSimulation, szName, OTMalloc<CGroupPins>((size)psParams->iGroups, asRoles, uiRoles, pcFamily));
	default:
		return NULL;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// What the editor places: eight bits, a quad 2 to 1 multiplexer, a 3 to 8
// decoder with two active low enables and one active high, a four bit
// adder.
//
//////////////////////////////////////////////////////////////////////////
void CLogicBlockView::GetDefaultParams(ELogicBlockKind eKind, SLogicBlockParams* psParams)
{
	memset(psParams, 0, sizeof(SLogicBlockParams));
	psParams->iBits = 8;
	psParams->iGroups = 1;
	psParams->iEnables = 1;
	switch (eKind)
	{
	case LBK_Multiplexer:
		psParams->iBits = 1;
		psParams->iGroups = 4;
		break;
	case LBK_Decoder:
		psParams->iBits = 3;
		psParams->iEnables = 3;
		psParams->iLowEnables = 2;
		break;
	case LBK_Adder:
	case LBK_Counter:
	case LBK_UpDownCounter:
	case LBK_Fifo:
		psParams->iBits = 4;
		break;
	case LBK_FlipFlops:
		psParams->iGroups = 2;
		break;
	default:
		break;
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Into the ranges the kind's chip can be.
//
//////////////////////////////////////////////////////////////////////////
static int ClampLogicBlockInt(int iValue, int iMinimum, int iMaximum)
{
	if (iValue < iMinimum)
	{
		return iMinimum;
	}
	if (iValue > iMaximum)
	{
		return iMaximum;
	}
	return iValue;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicBlockView::ClampParams(ELogicBlockKind eKind, SLogicBlockParams* psParams)
{
	switch (eKind)
	{
	case LBK_Multiplexer:
		psParams->iBits = ClampLogicBlockInt(psParams->iBits, 1, MULTIPLEXER_MAX_SELECT_BITS);
		break;
	case LBK_Decoder:
		psParams->iBits = ClampLogicBlockInt(psParams->iBits, 1, DECODER_MAX_ADDRESS_BITS);
		psParams->iEnables = ClampLogicBlockInt(psParams->iEnables, 0, DECODER_MAX_ENABLES);
		psParams->iLowEnables = ClampLogicBlockInt(psParams->iLowEnables, 0, psParams->iEnables);
		break;
	case LBK_Adder:
		psParams->iBits = ClampLogicBlockInt(psParams->iBits, 1, ADDER_MAX_BITS);
		break;
	case LBK_Counter:
		psParams->iBits = ClampLogicBlockInt(psParams->iBits, 1, 31);
		break;
	case LBK_RippleCounter:
		psParams->iBits = ClampLogicBlockInt(psParams->iBits, 1, RIPPLE_COUNTER_MAX_BITS);
		break;
	case LBK_Memory:
		psParams->iBits = ClampLogicBlockInt(psParams->iBits, 1, MEMORY_CHIP_MAX_ADDRESS);
		break;
	case LBK_BusBuffer:
		psParams->iEnables = ClampLogicBlockInt(psParams->iEnables, 1, BUS_BUFFER_MAX_ENABLES);
		psParams->iBits = ClampLogicBlockInt(psParams->iBits, 1, LOGIC_BLOCK_MAX_BITS);
		break;
	default:
		psParams->iBits = ClampLogicBlockInt(psParams->iBits, 1, LOGIC_BLOCK_MAX_BITS);
		break;
	}
	if (eKind == LBK_FlipFlops)
	{
		psParams->iGroups = ClampLogicBlockInt(psParams->iGroups, 1, FLIP_FLOP_ARRAY_MAX);
	}
	else
	{
		psParams->iGroups = ClampLogicBlockInt(psParams->iGroups, 1, LOGIC_BLOCK_MAX_GROUPS);
	}
	psParams->iPinSpacing = ClampLogicBlockInt(psParams->iPinSpacing, 1, LOGIC_BLOCK_MAX_PIN_SPACING);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicBlockView::Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts, ELogicBlockKind eKind, SLogicBlockParams* psParams)
{
	CIntegratedCircuitView::Init(x, y, eRotation, szName, szFamily, bExplicitPowerPorts);
	mszPinLayout.Init();
	meKind = eKind;
	msParams = *psParams;
	ClampParams(meKind, &msParams);

	CreateBlock(GetKindTitle(meKind), NULL, NULL);
	CreatePowerPortViews();
	CalculateBounds();
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicBlockView::Kill(void)
{
	mszPinLayout.Kill();
	CIntegratedCircuitView::Kill();
}


//////////////////////////////////////////////////////////////////////////
//
// One more pin on the end of a pin layout (see the class).
//
//////////////////////////////////////////////////////////////////////////
void CLogicBlockView::AppendPinLayout(CChars* pszPinLayout, const char* szPortName, bool bRight, int iRow)
{
	if (!pszPinLayout->Empty())
	{
		pszPinLayout->Append(',');
	}
	pszPinLayout->Append(szPortName);
	pszPinLayout->Append(bRight ? "=R" : "=L");
	pszPinLayout->Append((int32)iRow);
}


//////////////////////////////////////////////////////////////////////////
//
// Puts the pin a layout's entry ("D0=L4") names where it says.  False if
// the entry isn't one, or there's no such pin.
//
//////////////////////////////////////////////////////////////////////////
static bool PlaceLogicBlockPin(CArrayLogicBlockPin* pasPins, CArrayInt* paiPlaced, CChars* pszEntry)
{
	size			i;
	size			uiEquals;
	const char*		szPlace;
	int				iRow;
	SLogicBlockPin*	psPin;

	uiEquals = pszEntry->Find('=');
	if ((uiEquals == ARRAY_ELEMENT_NOT_FOUND) || (pszEntry->Length() < uiEquals + 3))
	{
		return false;
	}
	szPlace = pszEntry->Text(uiEquals + 1);
	if (((szPlace[0] != 'L') && (szPlace[0] != 'R')) || (szPlace[1] < '0') || (szPlace[1] > '9'))
	{
		return false;
	}
	iRow = atoi(&szPlace[1]);
	if (iRow > LOGIC_BLOCK_MAX_LAYOUT_ROW)
	{
		return false;
	}

	for (i = 0; i < pasPins->NumElements(); i++)
	{
		psPin = pasPins->Get(i);
		if ((StrLen(psPin->szPortName) == uiEquals) && (strncmp(psPin->szPortName, pszEntry->Text(), uiEquals) == 0))
		{
			psPin->bRight = (szPlace[0] == 'R');
			psPin->iRow = iRow;
			paiPlaced->SetValue(i, 1);
			return true;
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// Puts the pins, their rows in grid units, where the layout has them, and
// any it doesn't have below those, as far from each other as they were.
// False if the layout isn't one of these pins: the pins are then of no use.
//
//////////////////////////////////////////////////////////////////////////
static bool ApplyLogicBlockPinLayout(CArrayLogicBlockPin* pasPins, const char* szPinLayout, int iSpacing)
{
	CChars			szLayout;
	CArrayChars		aszEntries;
	CArrayInt		aiPlaced;
	size			i;
	bool			bValid;
	int				iLast;
	int				iFirstLeft;

	aiPlaced.Init();
	for (i = 0; i < pasPins->NumElements(); i++)
	{
		aiPlaced.Add(0);
	}
	szLayout.Init(szPinLayout);
	aszEntries.Init();
	szLayout.Split(&aszEntries, ',');
	bValid = true;
	for (i = 0; bValid && (i < aszEntries.NumElements()); i++)
	{
		bValid = PlaceLogicBlockPin(pasPins, &aiPlaced, aszEntries.Get(i));
	}
	aszEntries.Kill();
	szLayout.Kill();

	iLast = 0;
	iFirstLeft = INT_MAX;
	for (i = 0; i < pasPins->NumElements(); i++)
	{
		if (aiPlaced.GetValue(i) != 0)
		{
			iLast = (pasPins->Get(i)->iRow > iLast) ? pasPins->Get(i)->iRow : iLast;
		}
		else
		{
			iFirstLeft = (pasPins->Get(i)->iRow < iFirstLeft) ? pasPins->Get(i)->iRow : iFirstLeft;
		}
	}
	for (i = 0; i < pasPins->NumElements(); i++)
	{
		if (aiPlaced.GetValue(i) == 0)
		{
			pasPins->Get(i)->iRow += iLast + 2 * iSpacing - iFirstLeft;
		}
	}
	aiPlaced.Kill();
	return bValid;
}


//////////////////////////////////////////////////////////////////////////
//
// One port of all the bus's bits.
//
//////////////////////////////////////////////////////////////////////////
CPortView* CLogicBlockView::CreateBusPortView(SPortViewCreator* psCreator, int iBits, int32 x, int32 y, ERotation eInvertFacing)
{
	CArrayChars		aszNames;
	CChars			szName;
	int				i;
	CPortView*		pcPortView;

	aszNames.Init();
	for (i = 0; i < iBits; i++)
	{
		szName.Init(psCreator->szName);
		szName.Append(i);
		aszNames.Add(szName.Text());
		szName.Kill();
	}
	pcPortView = AddPortView(&aszNames, x, y);
	aszNames.Kill();
	LabelPortView(pcPortView, psCreator, eInvertFacing);
	return pcPortView;
}


//////////////////////////////////////////////////////////////////////////
//
// The block's pins as its kind has them, their rows in grid units.
//
//////////////////////////////////////////////////////////////////////////
void CLogicBlockView::GetSpacedPins(CArrayLogicBlockPin* pasPins, int iSpacing)
{
	size	i;

	GetBlockPins(pasPins);
	for (i = 0; i < pasPins->NumElements(); i++)
	{
		pasPins->Get(i)->iRow *= iSpacing;
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicBlockView::GetBlockPins(CArrayLogicBlockPin* pasPins)
{
	GetPins(meKind, &msParams, pasPins);
}


//////////////////////////////////////////////////////////////////////////
//
// The box, its pins a grid unit apart (or where szPinLayout, if it's not
// empty, has them) about the position, and its title inside its top (and
// subtitle inside its bottom).  False if the layout isn't one of its pins,
// which are then drawn as if there were none.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicBlockView::CreateBlock(const char* szTitle, const char* szSubtitle, const char* szPinLayout)
{
	CArrayLogicBlockPin		asPins;
	size					i;
	SLogicBlockPin*			psPin;
	int						iLast;
	int32					iFirst;
	float64					fTop;
	float64					fBottom;
	float64					fShort;
	int						iLeft;
	int						iRight;
	SPortViewCreator		sCreator;
	CPortView*				pcPortView;
	int32					y;
	int32					iSpacing;
	bool					bLayout;

	iSpacing = (msParams.iPinSpacing >= 1) ? msParams.iPinSpacing : 1;
	asPins.Init();
	GetSpacedPins(&asPins, iSpacing);
	bLayout = StrEmpty(szPinLayout) || ApplyLogicBlockPinLayout(&asPins, szPinLayout, iSpacing);
	if (!bLayout)
	{
		asPins.Kill();
		asPins.Init();
		GetSpacedPins(&asPins, iSpacing);
	}
	iLast = 0;
	for (i = 0; i < asPins.NumElements(); i++)
	{
		if (asPins.Get(i)->iRow > iLast)
		{
			iLast = asPins.Get(i)->iRow;
		}
	}
	//On the pins' grid.
	iFirst = -(iLast / iSpacing / 2) * iSpacing;
	fTop = iFirst - LOGIC_BLOCK_MARGIN;
	fBottom = iFirst + iLast + LOGIC_BLOCK_MARGIN;
	fShort = GetBlockMinHeight() - (fBottom - fTop);
	if (fShort > 0)
	{
		fTop -= floor(fShort / 2);
		fBottom += ceil(fShort / 2);
	}
	iRight = GetBlockHalfWidth();
	iLeft = -iRight;
	mcShapes.AddRectangle(iLeft, fTop, iRight, fBottom, true, true);

	for (i = 0; i < asPins.NumElements(); i++)
	{
		psPin = asPins.Get(i);
		sCreator.szText = psPin->szLabel;
		sCreator.szName = psPin->szPortName;
		sCreator.iPortCount = 1;
		sCreator.bClock = psPin->bClock;
		sCreator.bInverted = psPin->bInverted;
		y = iFirst + psPin->iRow;
		if (psPin->bRight)
		{
			pcPortView = (psPin->iBits > 1) ? CreateBusPortView(&sCreator, psPin->iBits, iRight, y, ROT_East) : CreateLabelledPortView(&sCreator, iRight, y, ROT_East);
			mcShapes.AddText(iRight - 0.6, y, pcPortView->GetText(), CF_SansSerif, LOGIC_BLOCK_FONT_SIZE, TA_Right);
		}
		else
		{
			pcPortView = (psPin->iBits > 1) ? CreateBusPortView(&sCreator, psPin->iBits, iLeft, y, ROT_West) : CreateLabelledPortView(&sCreator, iLeft, y, ROT_West);
			mcShapes.AddText(iLeft + (psPin->bClock ? 1.2 : 0.6), y, pcPortView->GetText(), CF_SansSerif, LOGIC_BLOCK_FONT_SIZE, TA_Left);
		}
	}
	asPins.Kill();

	if (!StrEmpty(szTitle))
	{
		mcShapes.AddText((iLeft + iRight) / 2.0, fTop + 1.2, szTitle, CF_SansSerifBold, LOGIC_BLOCK_FONT_SIZE, TA_Centre);
	}
	if (!StrEmpty(szSubtitle))
	{
		mcShapes.AddText((iLeft + iRight) / 2.0, fBottom - 1.2, szSubtitle, CF_SansSerifBold, LOGIC_BLOCK_FONT_SIZE, TA_Centre);
	}
	return bLayout;
}


//////////////////////////////////////////////////////////////////////////
//
// Half how wide the box is, and how high it is at least.
//
//////////////////////////////////////////////////////////////////////////
int CLogicBlockView::GetBlockHalfWidth(void) const { return LOGIC_BLOCK_RIGHT; }
int CLogicBlockView::GetBlockMinHeight(void) const { return 0; }


//////////////////////////////////////////////////////////////////////////
//
// The port view labelled szLabel (as it reads, without its overline) and
// inverted (a bubble) or not.  If none
// is, the only port view labelled szLabel.  NULL if there isn't one.
//
//////////////////////////////////////////////////////////////////////////
CPortView* CLogicBlockView::GetPortViewByLabel(const char* szLabel, bool bInverted)
{
	size		i;
	CPortView*	pcPortView;
	CPortView*	pcOnly;
	size		uiLabelled;

	pcOnly = NULL;
	uiLabelled = 0;
	for (i = 0; i < NumPortViews(); i++)
	{
		pcPortView = GetPortView(i);
		if (CircuitPlainTextEquals(pcPortView->GetText(), szLabel))
		{
			if (pcPortView->IsInverting() == bInverted)
			{
				return pcPortView;
			}
			pcOnly = pcPortView;
			uiLabelled++;
		}
	}
	return (uiLabelled == 1) ? pcOnly : NULL;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
CIntegratedCircuit* CLogicBlockView::CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily)
{
	return CreateChip(meKind, &msParams, pcSimulation, mszName.Text(), pcFamily);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CLogicBlockView::GetKindXMLName(ELogicBlockKind eKind)
{
	if ((eKind < 0) || (eKind >= LBK_NumKinds))
	{
		return NULL;
	}
	return gasLogicBlockKinds[eKind].szXMLName;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CLogicBlockView::GetKindTitle(ELogicBlockKind eKind)
{
	if ((eKind < 0) || (eKind >= LBK_NumKinds))
	{
		return NULL;
	}
	return gasLogicBlockKinds[eKind].szTitle;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CLogicBlockView::FindKind(const char* szXMLName, ELogicBlockKind* peKind)
{
	int		i;

	for (i = 0; i < LBK_NumKinds; i++)
	{
		if ((gasLogicBlockKinds[i].szXMLName != NULL) && (StringCompare(gasLogicBlockKinds[i].szXMLName, szXMLName) == 0))
		{
			*peKind = (ELogicBlockKind)i;
			return true;
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
const char* CLogicBlockView::GetType(void) { return GetKindTitle(GetBlockKind()); }
const char* CLogicBlockView::GetXMLName(void) const { return GetKindXMLName(GetBlockKind()); }
ELogicBlockKind CLogicBlockView::GetBlockKind(void) const { return meKind; }
ELogicBlockKind CLogicBlockView::GetKind(void) const { return meKind; }
const char* CLogicBlockView::GetPinLayout(void) const { return mszPinLayout.Text(); }
bool CLogicBlockView::CanHaveBuses(void) const { return false; }
bool CLogicBlockView::HasSinglePins(void) const { return CanHaveBuses() && !msParams.Has(LBF_Buses); }
const SLogicBlockParams* CLogicBlockView::GetParams(void) const { return &msParams; }
bool CLogicBlockView::HasTwoSupplies(void) const { return msParams.Has(LBF_TwoSupplies); }


//////////////////////////////////////////////////////////////////////////
//
// The block of a real part with its pins where mszPinLayout has them, its
// description at the top and its part number at the bottom.  A layout that
// isn't one of its pins is dropped.
//
//////////////////////////////////////////////////////////////////////////
void CLogicBlockView::CreatePartBlock(const char* szDescription, const char* szPartNumber)
{
	if (!CreateBlock(szDescription, szPartNumber, mszPinLayout.Text()))
	{
		mszPinLayout.Set("");
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicBlockView::SaveXMLLayout(CXMLWriter* pcWriter, bool bDefaultSinglePins)
{
	if (msParams.iPinSpacing > 1)
	{
		pcWriter->Attribute("pinSpacing", (int32)msParams.iPinSpacing);
	}
	if (CanHaveBuses() && (HasSinglePins() != bDefaultSinglePins))
	{
		pcWriter->Attribute("singlePins", !bDefaultSinglePins);
	}
	if (!mszPinLayout.Empty())
	{
		pcWriter->Attribute("pinLayout", mszPinLayout.Text());
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void SLogicBlockLayout::LoadXML(CMarkupTag* pcTag, bool bDefaultSinglePins)
{
	if (!pcTag->GetInt32Attribute("pinSpacing", &iPinSpacing))
	{
		iPinSpacing = 1;
	}
	szPinLayout = pcTag->GetStringAttribute("pinLayout");
	if (!pcTag->GetBoolAttribute("singlePins", &bSinglePins))
	{
		bSinglePins = bDefaultSinglePins;
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicBlockView::AddLayoutProperties(CComponentProperties* pcProperties)
{
	pcProperties->AddInteger("pinSpacing", (msParams.iPinSpacing >= 1) ? msParams.iPinSpacing : 1, 1, LOGIC_BLOCK_MAX_PIN_SPACING);
	if (CanHaveBuses())
	{
		pcProperties->AddBoolean("singlePins", HasSinglePins());
	}
	if (!mszPinLayout.Empty())
	{
		pcProperties->AddText("pinLayout", mszPinLayout.Text());
	}
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
void CLogicBlockView::GetLayoutFromProperties(CComponentProperties* pcProperties, SLogicBlockLayout* psLayout)
{
	psLayout->iPinSpacing = (int)pcProperties->GetInteger("pinSpacing", msParams.iPinSpacing);
	psLayout->szPinLayout = pcProperties->GetText("pinLayout", "");
	psLayout->bSinglePins = pcProperties->GetBoolean("singlePins", false);
}


//////////////////////////////////////////////////////////////////////////
//
// The kind's size: its bits and groups, and a bus buffer's enables and
// inversion, a multiplexer's enables and a decoder's.
//
//////////////////////////////////////////////////////////////////////////
void CLogicBlockView::SaveXMLAttributes(CXMLWriter* pcWriter)
{
	CIntegratedCircuitView::SaveXMLAttributes(pcWriter);
	pcWriter->Attribute("bitWidth", (int32)msParams.iBits);
	pcWriter->Attribute("groups", (int32)msParams.iGroups);
	if ((meKind == LBK_BusBuffer) || (meKind == LBK_Decoder))
	{
		pcWriter->Attribute("enables", (int32)msParams.iEnables);
	}
	if (meKind == LBK_Decoder)
	{
		pcWriter->Attribute("lowEnables", (int32)msParams.iLowEnables);
	}
	if (meKind == LBK_BusBuffer)
	{
		pcWriter->Attribute("inverting", msParams.Has(LBF_Inverting));
	}
	if (meKind == LBK_Multiplexer)
	{
		pcWriter->Attribute("channelEnables", msParams.Has(LBF_ChannelEnables));
		pcWriter->Attribute("disabledHighImpedance", msParams.Has(LBF_DisabledHighImpedance));
	}
	if (msParams.iPinSpacing > 1)
	{
		pcWriter->Attribute("pinSpacing", (int32)msParams.iPinSpacing);
	}
}


//////////////////////////////////////////////////////////////////////////
//
// The kind is the class's (see GetBlockKind).  Missing sizes are the
// defaults.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicBlockView::LoadXML(CMarkupTag* pcTag)
{
	SIntegratedCircuitXML	sIntegratedCircuit;
	ELogicBlockKind		eKind;
	SLogicBlockParams	sParams;
	int32				iValue;
	bool				bValue;

	eKind = GetBlockKind();
	if (!LoadIntegratedCircuitXML(pcTag, &sIntegratedCircuit))
	{
		return false;
	}
	GetDefaultParams(eKind, &sParams);
	if (pcTag->GetInt32Attribute("bitWidth", &iValue))
	{
		sParams.iBits = iValue;
	}
	if (pcTag->GetInt32Attribute("groups", &iValue))
	{
		sParams.iGroups = iValue;
	}
	if (pcTag->GetInt32Attribute("enables", &iValue))
	{
		sParams.iEnables = iValue;
	}
	if (pcTag->GetInt32Attribute("lowEnables", &iValue))
	{
		sParams.iLowEnables = iValue;
	}
	if (pcTag->GetBoolAttribute("inverting", &bValue))
	{
		sParams.Set(LBF_Inverting, bValue);
	}
	if (pcTag->GetBoolAttribute("channelEnables", &bValue))
	{
		sParams.Set(LBF_ChannelEnables, bValue);
	}
	if (pcTag->GetBoolAttribute("disabledHighImpedance", &bValue))
	{
		sParams.Set(LBF_DisabledHighImpedance, bValue);
	}
	if (pcTag->GetInt32Attribute("pinSpacing", &iValue))
	{
		sParams.iPinSpacing = iValue;
	}
	Init(sIntegratedCircuit.x, sIntegratedCircuit.y, sIntegratedCircuit.eRotation, sIntegratedCircuit.szName, sIntegratedCircuit.szFamily, sIntegratedCircuit.bExplicitPowerPorts, eKind, &sParams);
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
// Its size after its name and power, as it's saved.
//
//////////////////////////////////////////////////////////////////////////
void CLogicBlockView::GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	CComponentView::GetProperties(pcProperties, psContext);
	AddPowerProperties(pcProperties, psContext);
	pcProperties->AddInteger("bitWidth", msParams.iBits, 1, LOGIC_BLOCK_MAX_BITS);
	pcProperties->AddInteger("groups", msParams.iGroups, 1, LOGIC_BLOCK_MAX_GROUPS);
	if ((meKind == LBK_BusBuffer) || (meKind == LBK_Decoder))
	{
		pcProperties->AddInteger("enables", msParams.iEnables, 0, DECODER_MAX_ENABLES);
	}
	if (meKind == LBK_Decoder)
	{
		pcProperties->AddInteger("lowEnables", msParams.iLowEnables, 0, DECODER_MAX_ENABLES);
	}
	if (meKind == LBK_BusBuffer)
	{
		pcProperties->AddBoolean("inverting", msParams.Has(LBF_Inverting));
	}
	if (meKind == LBK_Multiplexer)
	{
		pcProperties->AddBoolean("channelEnables", msParams.Has(LBF_ChannelEnables));
		pcProperties->AddBoolean("disabledHighImpedance", msParams.Has(LBF_DisabledHighImpedance));
	}
	pcProperties->AddInteger("pinSpacing", (msParams.iPinSpacing >= 1) ? msParams.iPinSpacing : 1, 1, LOGIC_BLOCK_MAX_PIN_SPACING);
}


//////////////////////////////////////////////////////////////////////////
//
// Placed new with its kind's default size.
//
//////////////////////////////////////////////////////////////////////////
bool CLogicBlockView::InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts)
{
	SLogicBlockParams	sParams;
	CChars	szName;

	szName.Init();
	GetFreeReference(&szName, pcCircuit, PLACED_REFERENCE);
	GetDefaultParams(GetBlockKind(), &sParams);
	Init(x, y, eRotation, szName.Text(), PLACED_FAMILY, false, GetBlockKind(), &sParams);
	szName.Kill();
	return true;
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
bool CLogicBlockView::InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext)
{
	SLogicBlockParams	sParams;

	if (GetBlockKind() != meKind)
	{
		GetDefaultParams(GetBlockKind(), &msParams);
	}
	sParams = msParams;
	sParams.iBits = (int)pcProperties->GetInteger("bitWidth", sParams.iBits);
	sParams.iGroups = (int)pcProperties->GetInteger("groups", sParams.iGroups);
	sParams.iEnables = (int)pcProperties->GetInteger("enables", sParams.iEnables);
	sParams.iLowEnables = (int)pcProperties->GetInteger("lowEnables", sParams.iLowEnables);
	sParams.Set(LBF_Inverting, pcProperties->GetBoolean("inverting", sParams.Has(LBF_Inverting)));
	sParams.Set(LBF_ChannelEnables, pcProperties->GetBoolean("channelEnables", sParams.Has(LBF_ChannelEnables)));
	sParams.Set(LBF_DisabledHighImpedance, pcProperties->GetBoolean("disabledHighImpedance", sParams.Has(LBF_DisabledHighImpedance)));
	sParams.iPinSpacing = (int)pcProperties->GetInteger("pinSpacing", sParams.iPinSpacing);
	Init(x, y, eRotation, pcProperties->GetText("name", ""), pcProperties->GetText("family", ""), pcProperties->GetBoolean("explicitPowerPorts", mbExplicitPowerPorts), GetBlockKind(), &sParams);
	return true;
}

