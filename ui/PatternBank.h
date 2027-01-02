#pragma once
#include "../Pattern.h"
#include <cstdio>
#include <cstdlib>
#ifdef _WIN32
#include <direct.h>
#include <cwchar>
#else
#include <sys/stat.h>
#endif

namespace bvui {
// Explicit local slots shared by the app and plug-ins. UI thread only.
inline bool patternSlot(int slot, bv::Pattern& pattern, bool save) {
  if (slot<1 || slot>4 || (save && !pattern.valid())) return false;
#ifdef _WIN32
  auto root=_wgetenv(L"LOCALAPPDATA");
  wchar_t path[1024];
  if (!root || !*root || std::wcslen(root)>950) return false;
  std::swprintf(path,1024,L"%ls\\BeatVernier",root);
  if (save) _wmkdir(path);
  std::swprintf(path,1024,L"%ls\\BeatVernier\\rhythm-%d.bvp",root,slot);
  auto f=_wfopen(path,save ? L"wb" : L"rb");
#else
  auto root=std::getenv("HOME");
  char path[4096];
  if (!root || *root!='/' || std::snprintf(path,sizeof path,"%s/.beatvernier",root)>4000) return false;
  if (save) mkdir(path,0700);
  std::snprintf(path,sizeof path,"%s/.beatvernier/rhythm-%d.bvp",root,slot);
  auto f=std::fopen(path,save ? "wb" : "rb");
#endif
  if (!f) return false;
  auto word=pattern.pack();
  const bool ok=save ? std::fwrite(&word,sizeof word,1,f)==1 :
    std::fread(&word,sizeof word,1,f)==1 && std::fgetc(f)==EOF;
  if (std::fclose(f) || !ok) return false;
  const auto loaded=bv::Pattern::unpack(word);
  if (!loaded.valid() || loaded.pack()!=word) return false;
  pattern=loaded;
  return true;
}
}
