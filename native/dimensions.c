#include "app.h"

// Hull geometry uses model coordinates; deck and world distances are metres.
static const struct {
    float length, extension, mesh_length, mesh_width;
} hulls[] = {
    {32, 4, 105.1f, 108}, // KITE
    {25, 0, 123, 88},     // SWIFT
    {44, 12, 89.1f, 116}, // ATLAS
    {30, 3, 120, 96},     // MIRAGE
    {39, 8, 119, 118},    // HELIOS
};
float hull_length(int model) { return hulls[model].length; }
float deck_extension(int model) { return hulls[model].extension; }
float hull_scale(int model) { return hull_length(model) / hulls[model].mesh_length; }
float hull_beam(int model) { return hull_scale(model) * hulls[model].mesh_width; }
