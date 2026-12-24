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
#ifndef __LOGIC_BLOCK_VIEW_H__
#define __LOGIC_BLOCK_VIEW_H__
#include "BaseLib/ArrayTemplate.h"
#include "IntegratedCircuitView.h"


#define LOGIC_BLOCK_FONT_SIZE		8.0
#define LOGIC_BLOCK_NAME_LENGTH		16
#define LOGIC_BLOCK_MAX_BITS		32
#define LOGIC_BLOCK_MAX_GROUPS		4
#define LOGIC_BLOCK_MAX_PIN_SPACING	4
#define LOGIC_BLOCK_MAX_LAYOUT_ROW	1000

//The box's edges and the room above and below its pins for its titles.
#define LOGIC_BLOCK_LEFT			-5
#define LOGIC_BLOCK_RIGHT			5
#define LOGIC_BLOCK_MARGIN			3


//The generic chips drawn as a block of labelled pins.
enum ELogicBlockKind
{
	LBK_Register,
	LBK_Latch,
	LBK_BusBuffer,
	LBK_BusTransceiver,
	LBK_Multiplexer,
	LBK_Decoder,
	LBK_Adder,
	LBK_Comparator,
	LBK_Counter,
	LBK_FlipFlops,
	LBK_ResetRegister,
	LBK_LatchedTransceiver,
	LBK_Memory,
	LBK_CrystalDriver,
	LBK_SerialOscillator,
	LBK_Processor,
	LBK_BusSwitch,
	LBK_UpDownCounter,
	LBK_RippleCounter,
	LBK_ShiftRegister,
	LBK_RegisteredCounter,
	LBK_Fifo,
	LBK_ProgrammableLogic,
	LBK_LineTransceiver,
	LBK_RealTimeClock,
	LBK_ParallelInterface,
	LBK_SerialInterface,
	LBK_SynchronousMemory,
	LBK_SDCard,
	LBK_NumKinds
};


//What a block's chip has or hasn't, in SLogicBlockParams' uiFlags.
enum ELogicBlockFlag
{
	LBF_Inverting				= 0x001,	//A bus buffer's or multiplexer's outputs.
	LBF_ChannelEnables			= 0x002,	//A multiplexer has an enable for each channel, not one for all.
	LBF_DisabledHighImpedance	= 0x004,	//A multiplexer doesn't drive while it's disabled; otherwise it's low.
	LBF_SynchronousLoad			= 0x008,	//A counter loads on its clock.
	LBF_SynchronousReset		= 0x010,	//A counter resets on its clock.
	LBF_OneBased				= 0x020,	//An adder's bits are labelled from 1, as a 74LVC283's are.
	LBF_HighEnables				= 0x040,	//A bus buffer's or switch's enables are active high, as a 74LVC126's are.
	LBF_ClockOnly				= 0x080,	//Flip flops without a set, reset and inverted output, as a 74LVC1G79.
	LBF_TwoSupplies				= 0x100,	//A transceiver's or bus switch's B side is powered from a second VCC, as a 74LVC4245's is.
	LBF_Buses					= 0x200,	//A register's, bus buffer's or transceiver's sides, a shift register's outputs, or a memory's address and data, are each one port as wide, not a port a bit.
	LBF_BusSwitch				= 0x400,	//A multiplexer joins its output to the input it selects, both ways, as a 74CBT3257 does.
	LBF_Translator				= 0x800,	//A bus switch between two supplies, as an LSF0204 is.
};


//What sizes a block's chip: iBits is the bits of each group (a multiplexer's select bits, a decoder's or memory's address bits)
//and iGroups the groups (a multiplexer's channels).  A bus buffer has iEnables enables a group and a decoder iEnables
//in all, the first iLowEnables active low; a multiplexer and a bus transceiver have an enable, or none if it's 0; a bus
//switch has one a group.
struct SLogicBlockParams
{
	int		iBits;
	int		iGroups;
	int		iEnables;
	int		iLowEnables;
	uint32	uiFlags;  //ELogicBlockFlags.
	int		iPinSpacing;  //Grid units between pins down a side: 1, or 2 for a KiCad import.  0 (a part table's) is 1.

	bool	Has(ELogicBlockFlag eFlag) const { return (uiFlags & (uint32)eFlag) != 0; }
	void	Set(ELogicBlockFlag eFlag, bool bSet) { uiFlags = bSet ? (uiFlags | (uint32)eFlag) : (uiFlags & ~(uint32)eFlag); }
};


//One of a block's pins: its label, the name of its chip's port, which side and row it's on, and whether it's
//inverted (a bubble) or a clock (a notch).  A bus is one pin of iBits bits, its ports szPortName with 0 up after it.
struct SLogicBlockPin
{
	char	szLabel[LOGIC_BLOCK_NAME_LENGTH];
	char	szPortName[LOGIC_BLOCK_NAME_LENGTH];
	bool	bRight;
	int		iRow;
	int		iBits;
	bool	bInverted;
	bool	bClock;
};


typedef CArrayTemplate<SLogicBlockPin>	CArrayLogicBlockPin;


//How a real part's block is drawn: its pin spacing, its pin layout (see CLogicBlockView) or NULL, and whether a part with
//buses has a pin for each bit instead.  Init is one placed in Logicim's.  LoadXML's is as it was saved
//(CLogicBlockView::SaveXMLLayout): one saved before its part had buses has no singlePins, and has them single.  A part that
//always had them passes false for what no singlePins is, to both.
struct SLogicBlockLayout
{
	int				iPinSpacing;
	const char*		szPinLayout;
	bool			bSinglePins;

	void	Init(void) { iPinSpacing = 1; szPinLayout = NULL; bSinglePins = false; }
	void	LoadXML(CMarkupTag* pcTag, bool bDefaultSinglePins = true);
};


//A generic chip drawn as a box of labelled pins, inputs and controls down its left and outputs down its right a grid
//unit apart (or iPinSpacing), and its title at the top: a register, latch, bus buffer, bus transceiver, multiplexer, decoder, adder or
//equality comparator of any size (see SLogicBlockParams).  Each kind is saved as its own element ("Register") and is
//its own class below, so a view knows what it is before it's loaded.  The real 74 series parts made from them (see
//CLogic74PackageView) are drawn the same way with their part's labels.
//
//A pin layout puts the pins where another drawing of the chip has them (a KiCad symbol's), not where the kind does.  It's
//text, each pin's port with its side and how many grid units it is down it: "MR=L0,CP=L2,D0=L4,Q0=R4".  Pins it
//doesn't have are drawn below those it does.
class CLogicBlockView : public CIntegratedCircuitView
{
CONSTRUCTABLE(CLogicBlockView);
protected:
	ELogicBlockKind		meKind;
	SLogicBlockParams	msParams;
	CChars				mszPinLayout;

public:
			void						Init(int32 x, int32 y, ERotation eRotation, const char* szName, const char* szFamily, bool bExplicitPowerPorts, ELogicBlockKind eKind, SLogicBlockParams* psParams);
	virtual void						Kill(void) override;

	virtual const char*					GetType(void);
	virtual const char*					GetXMLName(void) const;
	virtual void						GetProperties(CComponentProperties* pcProperties, SComponentPropertiesContext* psContext);
	virtual bool						InitFromProperties(int32 x, int32 y, ERotation eRotation, CComponentProperties* pcProperties, SComponentPropertiesContext* psContext);
	virtual bool						InitPlaced(int32 x, int32 y, ERotation eRotation, CCircuitView* pcCircuit, CCircuitFonts* pcFonts);
	virtual bool						LoadXML(CMarkupTag* pcTag);
	virtual CIntegratedCircuit*			CreateIntegratedCircuit(CSubcircuitSimulation* pcSimulation, CFamilyVoltageConfiguration* pcFamily);
	virtual ELogicBlockKind				GetBlockKind(void) const;

			ELogicBlockKind				GetKind(void) const;
			const SLogicBlockParams*	GetParams(void) const;
			const char*					GetPinLayout(void) const;
			bool						HasSinglePins(void) const;
	virtual	bool						HasTwoSupplies(void) const override;
			CPortView*					GetPortViewByLabel(const char* szLabel, bool bInverted);

	static	const char*					GetKindXMLName(ELogicBlockKind eKind);
	static	const char*					GetKindTitle(ELogicBlockKind eKind);
	static	bool						FindKind(const char* szXMLName, ELogicBlockKind* peKind);
	static	void						GetDefaultParams(ELogicBlockKind eKind, SLogicBlockParams* psParams);
	static	void						ClampParams(ELogicBlockKind eKind, SLogicBlockParams* psParams);
	static	void						GetPins(ELogicBlockKind eKind, SLogicBlockParams* psParams, CArrayLogicBlockPin* pasPins);
	static	void						AppendPinLayout(CChars* pszPinLayout, const char* szPortName, bool bRight, int iRow);
	static	CIntegratedCircuit*			CreateChip(ELogicBlockKind eKind, SLogicBlockParams* psParams, CSubcircuitSimulation* pcSimulation, const char* szName, CFamilyVoltageConfiguration* pcFamily);

protected:
	virtual	void						SaveXMLAttributes(CXMLWriter* pcWriter);
	virtual	bool						CanHaveBuses(void) const;
			void						SaveXMLLayout(CXMLWriter* pcWriter, bool bDefaultSinglePins = true);
	virtual	int							GetBlockHalfWidth(void) const;
	virtual	int							GetBlockMinHeight(void) const;
			void						AddLayoutProperties(CComponentProperties* pcProperties);
			void						GetLayoutFromProperties(CComponentProperties* pcProperties, SLogicBlockLayout* psLayout);
			void						CreatePartBlock(const char* szDescription, const char* szPartNumber);
			CPortView*					CreateBusPortView(SPortViewCreator* psCreator, int iBits, int32 x, int32 y, ERotation eInvertFacing);
			void						GetSpacedPins(CArrayLogicBlockPin* pasPins, int iSpacing);
	virtual	void						GetBlockPins(CArrayLogicBlockPin* pasPins);
			bool						CreateBlock(const char* szTitle, const char* szSubtitle, const char* szPinLayout);
};


//A logic block of one kind.
#define LOGIC_BLOCK_KIND_VIEW(Class, Kind)																	class Class : public CLogicBlockView																			{																												CONSTRUCTABLE(Class);																							public:																												virtual ELogicBlockKind			GetBlockKind(void) const override { return Kind; }										};


LOGIC_BLOCK_KIND_VIEW(CRegisterView, LBK_Register)
LOGIC_BLOCK_KIND_VIEW(CLatchView, LBK_Latch)
LOGIC_BLOCK_KIND_VIEW(CBusBufferView, LBK_BusBuffer)
LOGIC_BLOCK_KIND_VIEW(CBusTransceiverView, LBK_BusTransceiver)
LOGIC_BLOCK_KIND_VIEW(CMultiplexerView, LBK_Multiplexer)
LOGIC_BLOCK_KIND_VIEW(CDecoderView, LBK_Decoder)
LOGIC_BLOCK_KIND_VIEW(CAdderView, LBK_Adder)
LOGIC_BLOCK_KIND_VIEW(CComparatorView, LBK_Comparator)


#endif // __LOGIC_BLOCK_VIEW_H__

