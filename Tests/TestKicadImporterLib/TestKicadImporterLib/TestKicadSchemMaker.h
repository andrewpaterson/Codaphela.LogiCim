#ifndef __TEST_KICAD_SCHEM_MAKER_H__
#define __TEST_KICAD_SCHEM_MAKER_H__


//Writes a small schematic for a test to szFilename, made of szParts: a part a line, its pins after semicolons, as
//
//  IC1 74LVC1G34; in A 2 D0; out Y 4 Q; pas GND 3 GND; pas 3V 5 3.3V
//  B1 Child Schematic=Child.kicad_sch; pas D 1 D0
//  SHEET Left Left.kicad_sch; in CLK PHI2
//
//A part is its reference, value and any fields, with a "+" for each space in them; a pin its type (in, out, tri, bi, pas, pin and pout for a power input and
//output, oc, nc), name, number and net.  A sheet is its name and file, and its pins' types, names and nets.  A net is a
//local label at the pin, a global one after "!" or a hierarchical one after ">", and "-" is none.
void	WriteTestSchematic(const char* szFilename, const char* szParts);


#endif // __TEST_KICAD_SCHEM_MAKER_H__

