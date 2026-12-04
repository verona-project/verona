#include "lld/Common/Driver.h"
LLD_HAS_DRIVER(elf)
LLD_HAS_DRIVER(macho)

#include "llvm/Object/ArchiveWriter.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/Error.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/raw_ostream.h"

extern "C" int verona_write_archive(const char *output, const char *input,
                                    int darwin) {
  llvm::SmallVector<llvm::NewArchiveMember, 1> members;
  auto member = llvm::NewArchiveMember::getFile(input, true);
  if (!member) {
    llvm::logAllUnhandledErrors(member.takeError(), llvm::errs(),
                                "verona archive: ");
    return 1;
  }
  members.push_back(std::move(*member));

  llvm::SmallString<256> model(output);
  llvm::SmallString<256> temporary;
  model.append(".tmp-%%%%%%");
  if (std::error_code ec = llvm::sys::fs::createUniqueFile(model, temporary)) {
    llvm::errs() << "verona archive: cannot create temporary output: "
                 << ec.message() << '\n';
    return 1;
  }

  const auto kind = darwin ? llvm::object::Archive::K_DARWIN
                           : llvm::object::Archive::K_GNU;
  if (llvm::Error error = llvm::writeArchive(
          temporary, members, llvm::SymtabWritingMode::NormalSymtab, kind,
          true, false)) {
    llvm::logAllUnhandledErrors(std::move(error), llvm::errs(),
                                "verona archive: ");
    llvm::sys::fs::remove(temporary);
    return 1;
  }

  if (std::error_code ec = llvm::sys::fs::rename(temporary, output)) {
    llvm::sys::fs::remove(temporary);
    llvm::errs() << "verona archive: cannot install output: " << ec.message()
                 << '\n';
    return 1;
  }
  return 0;
}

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
