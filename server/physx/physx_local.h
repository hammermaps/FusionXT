/*
physx_local.h - what the files of the PhysX implementation share
Copyright (C) 2012 Uncle Mike
Copyright (C) 2022 SNMetamorph

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/

#pragma once

constexpr float k_PaddingFactor = 0.49f;
constexpr float k_DefaultDensity = MetricDensityToEngine(900.f); // like wood
constexpr float k_WaterDensity = MetricDensityToEngine(1000.f);
constexpr float k_WaterLinearDragFactor = 500.f;
constexpr float k_WaterAngularDragFactor = 1.0f;
constexpr uint32_t k_SolverIterationCount = 4;
constexpr double k_SimulationStepSize = 1.0 / 100.0;

