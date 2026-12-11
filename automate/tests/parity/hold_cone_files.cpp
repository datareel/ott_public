// ----------------------------------------------------------- //
// C++ Source Code File
// C++ Compiler Used: GNU
// Produced By: DataReel Software Development Team
// File Creation Date: 12/08/2026
// Date Last Modified: 12/08/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
/*
Copyright (c) 2022-2026 DataReel Software Development

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version, with the additional terms in the
NOTICE file.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program. If not, see <https://www.gnu.org/licenses/>.

NOT FINANCIAL ADVICE: for data analysis only; see NOTICE.
*/
// SPDX-License-Identifier: GPL-3.0-or-later
// hold_cone_files DIR: writes hold_cone_case.h's bars and top list rows into DIR as osa_prod's hold_cone.py reads
// them (hold_cone_gen.sh runs it, then the Python).
// ----------------------------------------------------------- //
#include <cstdio>

#include "hold_cone_case.h"

int main(int argc, char **argv) {
  if(argc != 2) {
    std::fprintf(stderr, "usage: hold_cone_files DIR\n");
    return 2;
  }
  return parity::hold_cone_case_files(argv[1]) ? 0 : 1;
}
