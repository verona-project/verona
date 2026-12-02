#include "lld/Common/Driver.h"
LLD_HAS_DRIVER(elf)
LLD_HAS_DRIVER(macho)

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/raw_ostream.h"

extern "C" int verona_lld_link(const char *driver, const char *const *argv) {
  const lld::DriverDef drivers[] = {
      {lld::Gnu, &lld::elf::link},
      {lld::Darwin, &lld::macho::link},
  };
  llvm::SmallVector<const char *, 16> arguments;
  arguments.push_back(driver);
  while (*argv)
    arguments.push_back(*argv++);
  return lld::lldMain(arguments, llvm::outs(), llvm::errs(), drivers).retCode;
}
