// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

// Module: Nexium::Foundation

#pragma once

namespace Foundation::Config::Path
{
    /// The compiled-in project folder; use projectAbsPath from Configs.h instead.
    /// A plain string, so it is ready before the paths in Configs.cpp are built from it.
    extern const char* const projectDir;
} // namespace Foundation::Config::Path
