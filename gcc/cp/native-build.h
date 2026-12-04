/* Native libraries built from source for std::meta::native_call.
   Copyright (C) 2026 Free Software Foundation, Inc.

This file is part of GCC.

GCC is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 3, or (at your option)
any later version.

GCC is distributed in the hope that it will be useful, but
WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
General Public License for more details.

You should have received a copy of the GNU General Public License
along with GCC; see the file COPYING3.  If not see
<http://www.gnu.org/licenses/>.  */

#ifndef GCC_CP_NATIVE_BUILD_H
#define GCC_CP_NATIVE_BUILD_H

/* Find or build, in the cache, the object of every file of SOURCES
   compiled with OPTIONS (several at once); their paths go to OBJECTS and
   their content keys to KEYS, in the order of SOURCES.  False after an
   error at LOC.  Object-granular, so that other users (one object per
   template instantiation, say) add objects to the same cache.  */
extern bool native_build_objects (location_t loc,
				  const std::vector<std::string> &sources,
				  const std::string &options,
				  std::vector<std::string> &objects,
				  std::vector<std::string> &keys);

/* Find or build, in the cache, the shared library of the objects with the
   keys KEYS (paths OBJECTS) linked with OPTIONS: its path, or "" after an
   error at LOC.  */
extern std::string native_build_library (location_t loc,
					 const std::vector<std::string> &objects,
					 const std::vector<std::string> &keys,
					 const std::string &options);

/* The library of the files of -fnative-source= and the options of
   -fnative-source-options=: its path, or "" after an error at LOC.  */
extern std::string native_source_library (location_t loc);

#endif /* GCC_CP_NATIVE_BUILD_H */
