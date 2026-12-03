// The importer of the header unit emits the tagged symbols.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fno-inline" }

import "added-hash-2_a.H";

int use (H &h) { return h.added () + H::sdm; }

// { dg-final { scan-assembler "_ZNK1H5addedB19inj\[0-9a-f\]{16}Ev:" } }
// { dg-final { scan-assembler "_ZN1H3sdmB19inj\[0-9a-f\]{16}E" } }
