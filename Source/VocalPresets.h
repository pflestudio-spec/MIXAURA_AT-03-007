#pragma once

#include <array>

namespace mixaura
{
/**
    Factory starting points for vocal pitch correction.

    Artist names are reference labels for broad production approaches only. These
    settings do not model, synthesize, or attempt to reproduce any artist's voice.
    Keep the singer's own timbre and performance; choose the song's key/scale separately.
*/
struct VocalPreset
{
    const char* name;
    const char* styleDescription;
    float speedMs;
    float transitionMs;
    float toleranceCents;
    float toleranceMs;
    float amount;
    float humanize;
    bool vibratoEnabled;
    float vibratoDepth;
    float flexTune;
    float mix;
    float formantShiftSemitones;
    int formantMode; // 0 = Preserved, 1 = Follows Pitch
};

inline constexpr std::array<VocalPreset, 18> vocalPresets {{
    // General-purpose presets
    { "Vocal Perfeito", "Correção firme e equilibrada para voz principal", 20.0f, 120.0f, 0.0f, 0.0f, 1.00f, 0.20f, true, 1.00f, 0.00f, 1.0f, 0.0f, 0 },
    { "Natural Suave", "Correção discreta, preservando deslizes e vibrato", 60.0f, 160.0f, 10.0f, 40.0f, 0.80f, 0.50f, true, 1.00f, 0.30f, 1.0f, 0.0f, 0 },
    { "Pop Moderno", "Afinação rápida e estável para refrões pop", 12.0f, 60.0f, 0.0f, 0.0f, 1.00f, 0.10f, true, 0.60f, 0.00f, 1.0f, 0.0f, 0 },
    { "Balada", "Transições longas e vibrato natural para notas sustentadas", 45.0f, 200.0f, 8.0f, 60.0f, 0.90f, 0.60f, true, 1.00f, 0.20f, 1.0f, 0.0f, 0 },
    { "Rap Melódico", "Correção precisa sem eliminar o fraseado", 5.0f, 30.0f, 0.0f, 0.0f, 1.00f, 0.00f, true, 0.40f, 0.00f, 1.0f, 0.0f, 0 },
    { "Hard Tune (Trap)", "Efeito de afinação evidente e troca imediata de notas", 0.0f, 0.0f, 0.0f, 0.0f, 1.00f, 0.00f, false, 0.00f, 0.00f, 1.0f, 0.0f, 0 },

    // Artist references: generalized starting points, not voice replicas.
    { "Matuê — Trap Espacial", "Trap melódico amplo: correção firme, ataque rápido e transição curta", 4.0f, 38.0f, 0.0f, 0.0f, 1.00f, 0.04f, true, 0.45f, 0.04f, 1.0f, 0.0f, 0 },
    { "Teto — Trap Melódico", "Refrão melódico: afinação rápida com transições moderadas", 18.0f, 78.0f, 2.0f, 12.0f, 0.94f, 0.18f, true, 0.70f, 0.16f, 1.0f, 0.0f, 0 },
    { "Will — Funk BH", "Funk mineiro dançante: correção média e fraseado flexível", 32.0f, 110.0f, 7.0f, 25.0f, 0.88f, 0.32f, true, 0.90f, 0.28f, 1.0f, 0.0f, 0 },
    { "MC PH — Funk/Trap", "Funk-trap atual: afinação firme com transição curta", 8.0f, 42.0f, 0.0f, 0.0f, 0.98f, 0.06f, true, 0.50f, 0.05f, 1.0f, 0.0f, 0 },
    { "MC Livinho — Funk Melody/R&B", "Melodia aberta: correção suave, vibrato e glide preservados", 52.0f, 180.0f, 9.0f, 35.0f, 0.82f, 0.48f, true, 1.15f, 0.45f, 1.0f, 0.0f, 0 },
    { "Veigh — Trap Suave", "Trap melódico: correção moderada e ataque controlado", 40.0f, 145.0f, 8.0f, 30.0f, 0.84f, 0.42f, true, 0.80f, 0.40f, 1.0f, 0.0f, 0 },
    { "WIU — Trap Escuro", "Trap grave: afinação firme e pouca variação residual", 13.0f, 55.0f, 1.0f, 8.0f, 0.97f, 0.12f, false, 0.00f, 0.10f, 1.0f, 0.0f, 0 },
    { "KayBlack — Trap/R&B", "Vocal sentimental: transições longas e naturalidade", 45.0f, 165.0f, 9.0f, 38.0f, 0.83f, 0.50f, true, 1.00f, 0.47f, 1.0f, 0.0f, 0 },
    { "L7nnon — Rap Melódico", "Rap cantado: correção discreta e bastante liberdade de fraseado", 65.0f, 220.0f, 12.0f, 60.0f, 0.76f, 0.60f, true, 0.95f, 0.58f, 1.0f, 0.0f, 0 },
    { "MC Cabelinho — Funk/Trap", "Fusão de funk e trap: correção média e transição presente", 25.0f, 90.0f, 4.0f, 16.0f, 0.91f, 0.25f, true, 0.70f, 0.24f, 1.0f, 0.0f, 0 },
    { "Orochi — Trap/Rap Firme", "Rap/trap: ataque rápido e correção evidente", 10.0f, 45.0f, 0.0f, 0.0f, 0.97f, 0.10f, false, 0.00f, 0.08f, 1.0f, 0.0f, 0 },
    { "Sidoka — Trap Fluido", "Trap melódico: movimento vocal com correção controlada", 24.0f, 95.0f, 4.0f, 16.0f, 0.92f, 0.28f, true, 0.85f, 0.26f, 1.0f, 0.0f, 0 },
}};
} // namespace mixaura
