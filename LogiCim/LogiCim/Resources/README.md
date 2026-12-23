# Resources

What LogiCim loads at run time from its folder's `Resources` (`LogicimApp.cpp`): its fonts, its icons and the logic
families' timings.

| Files | Are | From |
|---|---|---|
| `InterVariable.ttf` | Third-party | Inter 4.001 (variable), by Rasmus Andersson, rsms.me/inter, under the SIL Open Font License 1.1. |
| `Fonts/*.ttf`, `Fonts/LiberationFonts-LICENSE.txt` | Third-party | Liberation Mono and Sans 2.1.5, by Red Hat, github.com/liberationfonts, under the SIL Open Font License 1.1 (the licence beside them). |
| `Icons/*.png` | Generated | `python3 Tools/ConvertLogicimIcons.py <Logicim>/res/icons LogiCim/Resources/Icons`, run in `LogiCim/LogiCim`: Logicim's KiCad style icons, recoloured for IntelliJ IDEA's dark theme. |
| `PropagationTimes.csv` | Source | Each logic family's timings and levels, from its maker's datasheet (the Manufacturer column).  LVC's are the 74LVC541's, which runs from 1.2V to 3.6V; its 5V rows are the single gates', which run to 5.5V (the 74LVC1G04's delays and levels, the 74LVC1G125's enable and disable times), as only they are on the HCP65's 5V rails.  CI is an input's typical capacitance in pF, from the family's 541 datasheet where it gives one.  HC's are the CD74HC244's (its CI the 74HC590's), AHC's the 74AHC125's and VHC's the 74VHC245's.  A row with a Part is that part's own, not its family's: the 74LVC4245's and the 74ALVC164245's, whose inputs are TTL on both supplies, each supply's rows the delays to the side it powers; and the memories', the SST39 flash's and the IS61C256AL's, IS61WV's and AS7C34096A's SRAM, whose levels are their datasheets' and whose delays, which only set an output's slew, are LVC's (their access times are in LogicimLib's MemoryParts.cpp).  The W65C816S's delays are its datasheet's greatest, as it gives no typical ones; the LTC6903's is its output's rise time; the 74LVC1GX04's are its datasheet's to Y, X2 being about 0.7ns quicker.  The last two never let go of an output, so their enable and disable times are LVC's and unused. |
