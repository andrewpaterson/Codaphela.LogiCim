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
#include "BaseLib/StringHelper.h"
#include "Logic74Parts.h"


static SLogic74Part gasLogic74Parts[] =
{
	{ "00",		"2-Input NAND",			L74K_Gates,	GF_Nand,		4,	2,	"nand gate", {},	{}, NULL, NULL },
	{ "02",		"2-Input NOR",			L74K_Gates,	GF_Nor,			4,	2,	"nor gate", {},	{}, NULL, NULL },
	{ "04",		"Inverter",				L74K_Gates,	GF_Inverter,	6,	1,	"inverter not", {},	{}, NULL, NULL },
	{ "08",		"2-Input AND",			L74K_Gates,	GF_And,			4,	2,	"and gate", {},	{}, NULL, NULL },
	{ "10",		"3-Input NAND",			L74K_Gates,	GF_Nand,		3,	3,	"nand gate", {},	{}, NULL, NULL },
	{ "11",		"3-Input AND",			L74K_Gates,	GF_And,			3,	3,	"and gate", {},	{}, NULL, NULL },
	{ "14",		"Schmitt Inverter",		L74K_Gates,	GF_Inverter,	6,	1,	"inverter not schmitt trigger", {},	{}, NULL, NULL },
	{ "17",		"Schmitt Buffer",		L74K_Gates,	GF_Buffer,		6,	1,	"buffer schmitt trigger", {},	{}, NULL, NULL },
	{ "20",		"4-Input NAND",			L74K_Gates,	GF_Nand,		2,	4,	"nand gate", {},	{}, NULL, NULL },
	{ "21",		"4-Input AND",			L74K_Gates,	GF_And,			2,	4,	"and gate", {},	{}, NULL, NULL },
	{ "27",		"3-Input NOR",			L74K_Gates,	GF_Nor,			3,	3,	"nor gate", {},	{}, NULL, NULL },
	{ "30",		"8-Input NAND",			L74K_Gates,	GF_Nand,		1,	8,	"nand gate", {},	{}, NULL, NULL },
	{ "32",		"2-Input OR",			L74K_Gates,	GF_Or,			4,	2,	"or gate", {},	{}, NULL, NULL },
	{ "34",		"Buffer",				L74K_Gates,	GF_Buffer,		6,	1,	"buffer driver", {},	{}, NULL, NULL },
	{ "86",		"2-Input XOR",			L74K_Gates,	GF_Xor,			4,	2,	"xor exclusive or gate", {},	{}, NULL, NULL },
	{ "132",	"2-Input Schmitt NAND",	L74K_Gates,	GF_Nand,		4,	2,	"nand gate schmitt trigger", {},	{}, NULL, NULL },
	{ "266",	"2-Input XNOR",			L74K_Gates,	GF_Xnor,		4,	2,	"xnor exclusive nor gate", {},	{}, NULL, NULL },
	{ "332",	"3-Input OR",			L74K_Gates,	GF_Or,			1,	3,	"or gate", {},	{}, NULL, NULL },

	//					Function									Units		Keywords															Block					Bits Groups Enables Low Flags PinSpacing			PinLabels SecondVccPins
	{ "74",		"D-Type Flip-Flop",							L74K_Block, GF_And, 2, 0,	"flip flop set reset",										LBK_FlipFlops,		{ 1, 2, 0, 0, 0, 0 }, NULL, NULL },
	{ "125",	"Quad Three State Buffer",					L74K_Block, GF_And, 1, 0,	"buffer three state tri enable",							LBK_BusBuffer,		{ 1, 4, 1, 0, 0, 0 }, NULL, NULL },
	{ "126",	"Quad Three State Buffer",					L74K_Block, GF_And, 1, 0,	"buffer three state tri enable high",						LBK_BusBuffer,		{ 1, 4, 1, 0, LBF_HighEnables, 0 }, NULL, NULL },
	{ "138",	"3-to-8 Line Decoder",						L74K_Block, GF_And, 1, 0,	"decoder demultiplexer",									LBK_Decoder,		{ 3, 1, 3, 2, 0, 0 }, NULL, NULL },
	{ "139",	"Dual 2-to-4 Line Decoder",					L74K_Block, GF_And, 1, 0,	"decoder demultiplexer",									LBK_Decoder,		{ 2, 2, 1, 1, 0, 0 }, NULL, NULL },
	{ "153",	"Dual 4-Input Multiplexer",					L74K_Block, GF_And, 1, 0,	"multiplexer selector data",								LBK_Multiplexer,	{ 2, 2, 1, 0, LBF_ChannelEnables, 0 }, NULL, NULL },
	{ "157",	"Quad 2-Input Multiplexer",					L74K_Block, GF_And, 1, 0,	"multiplexer selector data",								LBK_Multiplexer,	{ 1, 4, 1, 0, 0, 0 }, NULL, NULL },
	{ "161",	"4-Bit Binary Counter",						L74K_Block, GF_And, 1, 0,	"counter binary synchronous",								LBK_Counter,		{ 4, 1, 0, 0, LBF_SynchronousLoad, 0 }, NULL, NULL },
	{ "163",	"4-Bit Binary Counter",						L74K_Block, GF_And, 1, 0,	"counter binary synchronous reset",							LBK_Counter,		{ 4, 1, 0, 0, LBF_SynchronousLoad | LBF_SynchronousReset, 0 }, NULL, NULL },
	{ "193",	"4-Bit Up Down Counter",					L74K_Block, GF_And, 1, 0,	"counter binary up down presettable",						LBK_UpDownCounter,	{ 4, 1, 0, 0, 0, 0 }, NULL, NULL },
	{ "240",	"Octal Inverting Buffer",					L74K_Block, GF_And, 1, 0,	"buffer line driver inverting three state",					LBK_BusBuffer,		{ 4, 2, 1, 0, LBF_Inverting, 0 }, NULL, NULL },
	{ "244",	"Octal Buffer",								L74K_Block, GF_And, 1, 0,	"buffer line driver three state",							LBK_BusBuffer,		{ 4, 2, 1, 0, 0, 0 }, NULL, NULL },
	{ "245",	"Octal Bus Transceiver",					L74K_Block, GF_And, 1, 0,	"transceiver bus bidirectional three state",				LBK_BusTransceiver,	{ 8, 1, 1, 0, LBF_Buses, 0 }, NULL, NULL },
	{ "257",	"Quad 2-Input Multiplexer",					L74K_Block, GF_And, 1, 0,	"multiplexer selector data three state",					LBK_Multiplexer,	{ 1, 4, 1, 0, LBF_DisabledHighImpedance, 0 }, NULL, NULL },
	{ "273",	"Octal Reset Register",						L74K_Block, GF_And, 1, 0,	"register flip flop edge master reset clear",				LBK_ResetRegister,	{ 8, 1, 0, 0, LBF_Buses, 0 }, NULL, NULL },
	{ "283",	"4-Bit Binary Full Adder",					L74K_Block, GF_And, 1, 0,	"adder sum carry arithmetic",								LBK_Adder,			{ 4, 1, 0, 0, LBF_OneBased, 0 }, NULL, NULL },
	{ "373",	"Octal D-Type Latch",						L74K_Block, GF_And, 1, 0,	"latch transparent three state",							LBK_Latch,			{ 8, 1, 0, 0, LBF_Buses, 0 }, NULL, NULL },
	{ "374",	"Octal D-Type Register",					L74K_Block, GF_And, 1, 0,	"register flip flop edge three state",						LBK_Register,		{ 8, 1, 0, 0, LBF_Buses, 0 }, NULL, NULL },
	{ "521",	"8-Bit Identity Comparator",				L74K_Block, GF_And, 1, 0,	"comparator equality identity",								LBK_Comparator,		{ 8, 1, 0, 0, 0, 0 }, NULL, NULL },
	{ "540",	"Octal Inverting Buffer",					L74K_Block, GF_And, 1, 0,	"buffer line driver inverting three state",					LBK_BusBuffer,		{ 8, 1, 2, 0, LBF_Inverting | LBF_Buses, 0 }, NULL, NULL },
	{ "541",	"Octal Buffer",								L74K_Block, GF_And, 1, 0,	"buffer line driver three state",							LBK_BusBuffer,		{ 8, 1, 2, 0, LBF_Buses, 0 }, NULL, NULL },
	{ "543",	"Latched Transceiver",						L74K_Block, GF_And, 1, 0,	"transceiver bus bidirectional registered latch three state",LBK_LatchedTransceiver,{ 8, 1, 0, 0, LBF_Buses, 0 }, NULL, NULL },
	{ "573",	"Octal D-Type Latch",						L74K_Block, GF_And, 1, 0,	"latch transparent three state",							LBK_Latch,			{ 8, 1, 0, 0, LBF_Buses, 0 }, NULL, NULL },
	{ "574",	"Octal D-Type Register",					L74K_Block, GF_And, 1, 0,	"register flip flop edge three state",						LBK_Register,		{ 8, 1, 0, 0, LBF_Buses, 0 }, NULL, NULL },
	{ "590",	"8-Bit Binary Counter",						L74K_Block, GF_And, 1, 0,	"counter binary register three state",						LBK_RegisteredCounter,{ 8, 1, 1, 0, LBF_Buses, 0 }, NULL, NULL },
	{ "595",	"8-Bit Shift Register",						L74K_Block, GF_And, 1, 0,	"shift register serial storage latch three state",			LBK_ShiftRegister,	{ 8, 1, 1, 0, LBF_Buses, 0 }, NULL, NULL },
	{ "688",	"8-Bit Identity Comparator",				L74K_Block, GF_And, 1, 0,	"comparator equality identity",								LBK_Comparator,		{ 8, 1, 0, 0, 0, 0 }, NULL, NULL },
	{ "0204",	"Quad Level Translator",					L74K_Block, GF_And, 1, 0,	"bus switch bidirectional level translator dual supply",	LBK_BusSwitch,		{ 4, 1, 1, 0, LBF_HighEnables | LBF_TwoSupplies | LBF_Translator, 0 }, "OE=EN", "14" },
	{ "3244",	"Dual 4-Bit Bus Switch",					L74K_Block, GF_And, 1, 0,	"bus switch",												LBK_BusSwitch,		{ 4, 2, 1, 0, 0, 0 }, NULL, NULL },
	{ "3251",	"1-of-8 Bus Switch",						L74K_Block, GF_And, 1, 0,	"multiplexer bus switch",									LBK_Multiplexer,	{ 3, 1, 1, 0, LBF_DisabledHighImpedance | LBF_BusSwitch, 0 }, NULL, NULL },
	{ "3253",	"Dual 1-of-4 Bus Switch",					L74K_Block, GF_And, 1, 0,	"multiplexer bus switch quickswitch",						LBK_Multiplexer,	{ 2, 2, 1, 0, LBF_ChannelEnables | LBF_DisabledHighImpedance | LBF_BusSwitch, 0 }, NULL, NULL },
	{ "3257",	"Quad 1-of-2 Bus Switch",					L74K_Block, GF_And, 1, 0,	"multiplexer bus switch",									LBK_Multiplexer,	{ 1, 4, 1, 0, LBF_DisabledHighImpedance | LBF_BusSwitch, 0 }, "1I0=1B1,1I1=1B2,1Y=1A,2I0=2B1,2I1=2B2,2Y=2A,3I0=3B1,3I1=3B2,3Y=3A,4I0=4B1,4I1=4B2,4Y=4A", NULL },
	{ "4040",	"12-Bit Ripple Counter",					L74K_Block, GF_And, 1, 0,	"counter binary ripple divider",							LBK_RippleCounter,	{ 12, 1, 0, 0, 0, 0 }, NULL, NULL },
	{ "4245",	"Octal Translator",							L74K_Block, GF_And, 1, 0,	"transceiver bus bidirectional level translator dual supply",LBK_BusTransceiver,	{ 8, 1, 1, 0, LBF_TwoSupplies | LBF_Buses, 0 }, NULL, "23,24" },
	{ "40105",	"16-Word FIFO",								L74K_Block, GF_And, 1, 0,	"fifo first in first out register queue three state",		LBK_Fifo,			{ 4, 1, 1, 0, 0, 0 }, NULL, NULL },
	{ "16244",	"16-Bit Buffer",							L74K_Block, GF_And, 1, 0,	"buffer line driver three state",							LBK_BusBuffer,		{ 4, 4, 1, 0, 0, 0 }, NULL, NULL },
	{ "16373",	"16-Bit D-Type Latch",						L74K_Block, GF_And, 1, 0,	"latch transparent three state",							LBK_Latch,			{ 8, 2, 0, 0, LBF_Buses, 0 }, NULL, NULL },
	{ "16374",	"16-Bit D-Type Register",					L74K_Block, GF_And, 1, 0,	"register flip flop edge three state",						LBK_Register,		{ 8, 2, 0, 0, LBF_Buses, 0 }, NULL, NULL },
	{ "164245",	"16-Bit Translator",						L74K_Block, GF_And, 1, 0,	"transceiver bus bidirectional level translator dual supply",LBK_BusTransceiver,	{ 8, 2, 1, 0, LBF_TwoSupplies | LBF_Buses, 0 }, NULL, "7,18" },
	{ "1G79",	"D-Type Flip-Flop",							L74K_Block, GF_And, 1, 0,	"flip flop",												LBK_FlipFlops,		{ 1, 1, 0, 0, LBF_ClockOnly, 0 }, NULL, NULL },
	{ "1G98",	"Configurable Gate",						L74K_Block, GF_And, 1, 0,	"gate configurable multiplexer nand nor schmitt trigger",	LBK_Multiplexer,	{ 1, 1, 0, 0, LBF_Inverting, 0 }, "I0=IN1,I1=IN0,S=IN2", NULL },
	{ "1G125",	"Three State Buffer",						L74K_Block, GF_And, 1, 0,	"buffer three state tri enable",							LBK_BusBuffer,		{ 1, 1, 1, 0, 0, 0 }, NULL, NULL },
	{ "1G126",	"Three State Buffer",						L74K_Block, GF_And, 1, 0,	"buffer three state tri enable high",						LBK_BusBuffer,		{ 1, 1, 1, 0, LBF_HighEnables, 0 }, NULL, NULL },
	{ "1G157",	"2-Input Multiplexer",						L74K_Block, GF_And, 1, 0,	"multiplexer selector data",								LBK_Multiplexer,	{ 1, 1, 0, 0, 0, 0 }, NULL, NULL },
	{ "1GX04",	"Crystal Driver",							L74K_Block, GF_And, 1, 0,	"inverter buffer crystal oscillator driver unbuffered",		LBK_CrystalDriver,	{ 1, 1, 0, 0, 0, 0 }, NULL, NULL },
	{ "2G125",	"Dual Three State Buffer",					L74K_Block, GF_And, 1, 0,	"buffer three state tri enable",							LBK_BusBuffer,		{ 1, 2, 1, 0, 0, 0 }, NULL, NULL },
	{ "2T45",	"Dual Translator",							L74K_Block, GF_And, 1, 0,	"transceiver bidirectional level translator dual supply",	LBK_BusTransceiver,	{ 2, 1, 0, 0, LBF_TwoSupplies, 0 }, NULL, "8" },
};


//The CBT parts are Texas Instruments' 74CBT3244 and Philips' CBT3244A.
static SLogic74BareFamily gasLogic74BareFamilies[] =
{
	{ "CBT",	false },
	{ "LSF",	true },
	{ "PI3B",	true },
	{ "QS",		true },
};


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
size NumLogic74Parts(void)
{
	return sizeof(gasLogic74Parts) / sizeof(SLogic74Part);
}


//////////////////////////////////////////////////////////////////////////
//
//
//////////////////////////////////////////////////////////////////////////
SLogic74Part* GetLogic74Part(size uiIndex)
{
	if (uiIndex >= NumLogic74Parts())
	{
		return NULL;
	}
	return &gasLogic74Parts[uiIndex];
}


//////////////////////////////////////////////////////////////////////////
//
// A small logic part ("2G04") without a row of its own is the gates or
// flip flops after the G with the count before it: any other part's groups
// aren't its small part's.  False for a part type there's no row for.
//
//////////////////////////////////////////////////////////////////////////
bool FindLogic74Part(SLogic74PartType* psType, const char* szPartType)
{
	size			i;
	SLogic74Part*	psPart;

	psType->psPart = NULL;
	psType->iUnitCount = 0;
	if (StrEmpty(szPartType))
	{
		return false;
	}

	for (i = 0; i < NumLogic74Parts(); i++)
	{
		if (StringCompare(gasLogic74Parts[i].szPartType, szPartType) == 0)
		{
			psType->psPart = &gasLogic74Parts[i];
			psType->iUnitCount = gasLogic74Parts[i].iUnitCount;
			return true;
		}
	}

	if ((szPartType[0] < '1') || (szPartType[0] > '9') || (szPartType[1] != 'G'))
	{
		return false;
	}
	for (i = 0; i < NumLogic74Parts(); i++)
	{
		psPart = &gasLogic74Parts[i];
		if ((StringCompare(psPart->szPartType, &szPartType[2]) == 0) && ((psPart->eKind == L74K_Gates) || (psPart->eBlock == LBK_FlipFlops)))
		{
			psType->psPart = psPart;
			psType->iUnitCount = szPartType[0] - '0';
			return true;
		}
	}
	return false;
}


//////////////////////////////////////////////////////////////////////////
//
// The family that szPartNumber starts with, of those that start one without
// a 74, or NULL: "CBT" of "CBT3244AD".
//
//////////////////////////////////////////////////////////////////////////
SLogic74BareFamily* FindLogic74BareFamily(const char* szPartNumber)
{
	size	i;

	for (i = 0; i < sizeof(gasLogic74BareFamilies) / sizeof(SLogic74BareFamily); i++)
	{
		if (StringStartsWith(szPartNumber, gasLogic74BareFamilies[i].szFamily))
		{
			return &gasLogic74BareFamilies[i];
		}
	}
	return NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// 74, the family and the type: "74LVC00".  A few makers' bus switches don't
// have the 74: "QS3253".
//
//////////////////////////////////////////////////////////////////////////
void GetLogic74PartNumber(CChars* psz, const char* szFamily, const char* szPartType)
{
	SLogic74BareFamily*	psFamily;

	psFamily = FindLogic74BareFamily(szFamily);
	if ((psFamily == NULL) || !psFamily->bNever74)
	{
		psz->Append("74");
	}
	psz->Append(szFamily);
	psz->Append(szPartType);
}


//////////////////////////////////////////////////////////////////////////
//
// Its count of units and what they are, "Quad 2-Input NAND", or for a
// part of one unit that isn't gates what it is, "Octal D-Type Latch".
//
//////////////////////////////////////////////////////////////////////////
void GetLogic74Description(CChars* psz, SLogic74PartType* psType)
{
	const char*		aszCounts[] = { "", "Single", "Dual", "Triple", "Quad", "", "Hex", "", "Octal" };

	if (((psType->psPart->eKind == L74K_Gates) || (psType->iUnitCount > 1)) && (psType->iUnitCount >= 1) && (psType->iUnitCount <= 8) && !StrEmpty(aszCounts[psType->iUnitCount]))
	{
		psz->Append(aszCounts[psType->iUnitCount]);
		psz->Append(' ');
	}
	psz->Append(psType->psPart->szFunction);
}

