/* info.c — what the image says of itself (design.md §14): the binary info
 * that picotool and the PicoCalc shell's uf2info read from the .uf2.
 *
 * The name, and the description CMakeLists.txt gives, are the SDK's to
 * place. The version and the build date are here because both are known
 * only at build time (cmake/version.cmake): the SDK's own date is
 * __DATE__ in a file of its own, which an incremental build does not
 * compile again, so it is turned off (PICO_NO_BI_PROGRAM_BUILD_DATE). */

#include "pico/binary_info.h"

#include "pico_atom_version.h"

bi_decl(bi_program_version_string(PICO_ATOM_VERSION))
bi_decl(bi_program_build_date_string(PICO_ATOM_BUILD_DATE))
