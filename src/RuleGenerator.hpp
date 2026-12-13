// RuleGenerator.hpp
// Random rule generator for the LSystem module.
// Extracted from LSystem.cpp to keep the main module focused
// on runtime and UI. Does not depend on Module: receives a GeneratorConfig
// and returns a GeneratedRuleSet.
#pragma once

#include <string>
#include <vector>
#include <random>
#include <algorithm>
#include <cstdint>
#include <functional>
#include "LSystemEngine.hpp"

namespace lgen {

// =======================================================================
// Tempo-aware durations
// =======================================================================
// Picks a duration token (in pulses) whose real-time length is close to
// targetSeconds at the given tempo. This is what keeps generated rhythms
// musical whether the clock runs at 60 or 200 BPM: at fast tempo it prefers
// longer note values, at slow tempo shorter ones, so a step always lasts a
// sensible amount of wall-clock time instead of a fixed fraction of a pulse.
struct DurCand { const char* tok; float pulses; };
inline const DurCand* durationCandidates(size_t& n) {
    static const DurCand cands[] = {
        {"1/8", 0.125f}, {"1/6", 1.f / 6.f}, {"1/4", 0.25f}, {"1/3", 1.f / 3.f},
        {"1/2", 0.5f},   {"2/3", 2.f / 3.f}, {"3/4", 0.75f}, {"1", 1.f},
        {"3/2", 1.5f},   {"2", 2.f},         {"3", 3.f},     {"4", 4.f},
    };
    n = sizeof(cands) / sizeof(cands[0]);
    return cands;
}

// Deterministic: the candidate whose real-time length is closest to
// targetSeconds at the given tempo. At 120 BPM a 0.125 s target is exactly
// "1/4", so a reference-tempo groove is left untouched.
inline std::string nearestDurationToken(float bpm, float targetSeconds) {
    if (!(bpm > 0.f) || !std::isfinite(bpm)) bpm = 120.f;
    float targetPulses = targetSeconds * bpm / 60.f;
    size_t N;
    const DurCand* cands = durationCandidates(N);
    const char* best = cands[0].tok;
    float bestD = 1e9f;
    for (size_t k = 0; k < N; k++) {
        float d = std::fabs(cands[k].pulses - targetPulses);
        if (d < bestD) { bestD = d; best = cands[k].tok; }
    }
    return best;
}

inline std::string pickDurationToken(std::mt19937& rng, float bpm,
                                     float targetSeconds, float spread) {
    size_t N;
    const DurCand* cands = durationCandidates(N);
    if (!(bpm > 0.f) || !std::isfinite(bpm)) bpm = 120.f;
    float secPerPulse = 60.f / bpm;
    float targetPulses = targetSeconds / secPerPulse;
    if (targetPulses < 0.05f) targetPulses = 0.05f;
    float sigma = std::max(0.12f, spread * targetPulses);
    float w[N];
    float tot = 0.f;
    for (size_t k = 0; k < N; k++) {
        float d = (cands[k].pulses - targetPulses) / sigma;
        w[k] = std::exp(-0.5f * d * d);
        tot += w[k];
    }
    std::uniform_real_distribution<float> dist(0.f, tot);
    float r = dist(rng), acc = 0.f;
    for (size_t k = 0; k < N; k++) {
        acc += w[k];
        if (r <= acc) return cands[k].tok;
    }
    return cands[N - 1].tok;
}

// =======================================================================
// Types and configuration
// =======================================================================

enum GenStyle {
    STYLE_MELODIC = 0,
    STYLE_ACID_TECHNO,
    STYLE_AMBIENT,
    STYLE_COMPLEX_CHAOS,
    NUM_GEN_STYLES
};

struct GenProfile {
    int minSteps = 2;
    int maxSteps = 3;
    float rProb = 0.35f;
    float kProb = 0.25f;
    float lProb = 0.15f;
    float listProb = 0.25f;
    float restProb = 0.12f;
    float glideProb = 0.20f;
    float repeatProb = 0.30f;
    float branchExitProb = 0.35f;
// Target real-time length of a "normal" step, in seconds. Durations are drawn
// around it using the current tempo (see pickDurationToken), so the same style
// stays musical at any clock speed.
    float stepSeconds = 0.5f;
};

// Environment parameters that the generator needs to know.
struct GeneratorConfig {
    int numFields = 7;
    int ruleFieldMaxChars = 50;
    int listFieldMaxChars = 24;
    int gradeMin = -8;
    int gradeMax = 16;
    // Tempo of the incoming clock in BPM (the module passes 120 when no
    // clock is connected). Used to choose musically-sized durations.
    float bpm = 120.f;
};

// Result of a complete generation.
struct GeneratedRuleSet {
    std::vector<std::string> rules;   // one entry per rule field
    std::string gradePool;            // text for the 'r' degree pool
    std::string durationPool;         // text for the 'r' duration pool
};

// =======================================================================
// Profile by style
// =======================================================================

inline GenProfile getProfileForStyle(GenStyle style) {
    GenProfile p;
    switch (style) {
        case STYLE_ACID_TECHNO:
            p.minSteps = 2;
            p.maxSteps = 3;
            p.rProb = 0.35f;
            p.kProb = 0.30f;
            p.lProb = 0.15f;
            p.listProb = 0.20f;
            p.restProb = 0.18f;
            p.glideProb = 0.35f;
            p.repeatProb = 0.45f;
            p.branchExitProb = 0.30f;
            p.stepSeconds = 0.30f; // short, driving
            break;
        case STYLE_AMBIENT:
            p.minSteps = 2;
            p.maxSteps = 2;
            p.rProb = 0.32f;
            p.kProb = 0.22f;
            p.lProb = 0.15f;
            p.listProb = 0.28f;
            p.restProb = 0.16f; // breathing: silences are part of the style
            p.glideProb = 0.30f;
            p.repeatProb = 0.60f;
            p.branchExitProb = 0.40f;
            p.stepSeconds = 1.25f; // long, breathing
            break;
        case STYLE_COMPLEX_CHAOS:
            p.minSteps = 2;
            p.maxSteps = 3;
            p.rProb = 0.40f;
            p.kProb = 0.25f;
            p.lProb = 0.20f;
            p.listProb = 0.40f;
            p.restProb = 0.15f;
            p.glideProb = 0.25f;
            p.repeatProb = 0.45f;
            p.branchExitProb = 0.50f;
            p.stepSeconds = 0.50f;
            break;
        case STYLE_MELODIC:
        default:
            // Clean and singable: mostly fixed contour notes with only a
            // touch of randomness, few rests, no 'l'.
            p.minSteps = 2;
            p.maxSteps = 3;
            p.rProb = 0.15f;
            p.kProb = 0.10f;
            p.lProb = 0.0f;
            p.listProb = 0.08f;
            p.restProb = 0.08f;
            p.glideProb = 0.18f;
            p.repeatProb = 0.55f;
            p.branchExitProb = 0.30f;
            p.stepSeconds = 0.60f;
            break;
    }
    return p;
}

// =======================================================================
// Seed
// =======================================================================

// Deterministic for the same text. If seedText is empty, generates one
// random and writes it back to seedText.
inline uint32_t resolveSeed(std::string& seedText) {
    if (seedText.empty()) {
        std::random_device rd;
        uint32_t s = rd();
        seedText = std::to_string(s);
        return s;
    }
    try {
        unsigned long v = std::stoul(seedText);
        return (uint32_t)(v & 0xFFFFFFFFu);
    } catch (...) {
        return (uint32_t)(std::hash<std::string>{}(seedText) & 0xFFFFFFFFu);
    }
}

// =======================================================================
// Pool generation for 'r'
// =======================================================================

inline void generatePools(std::mt19937& rng, GenStyle style,
                          const GeneratorConfig& cfg,
                          std::string& gradePoolOut,
                          std::string& durationPoolOut) {
    // ---- 1. Degree pool ----------------------------------------
    std::vector<std::pair<int, int>> degCandidates;
    switch (style) {
        case STYLE_ACID_TECHNO:
            degCandidates = {{1, 5}, {-3, 2}, {8, 3}, {3, 2}, {5, 2}, {-1, 1}};
            break;
        case STYLE_AMBIENT:
            degCandidates = {{1, 4}, {3, 3}, {5, 3}, {7, 2}, {8, 2}, {10, 1}};
            break;
        case STYLE_COMPLEX_CHAOS:
            degCandidates = {{1, 4}, {2, 2}, {3, 3}, {5, 3}, {7, 2}, {-2, 1}};
            break;
        case STYLE_MELODIC:
        default:
            degCandidates = {{1, 4}, {3, 3}, {5, 3}, {7, 2}, {8, 2}, {-2, 1}};
            break;
    }
    std::shuffle(degCandidates.begin(), degCandidates.end(), rng);

    std::string dStr;
    for (size_t i = 0; i < degCandidates.size(); i++) {
        int g = std::max(cfg.gradeMin, std::min(cfg.gradeMax, degCandidates[i].first));
        int w = degCandidates[i].second;
        std::string item = std::to_string(g) + (w > 1 ? ":" + std::to_string(w) : "");
        if (!dStr.empty() &&
            dStr.size() + 1 + item.size() > (size_t)cfg.listFieldMaxChars) break;
        if (!dStr.empty()) dStr += ",";
        dStr += item;
    }
    gradePoolOut = dStr;

    // ---- 2. Duration pool ------------------------------------
    // Tempo-aware: pick four distinct durations around the style's target
    // step length so the 'r' pool stays musical at any clock speed.
    GenProfile prof = getProfileForStyle(style);
    std::vector<std::pair<std::string, int>> durCandidates;
    {
        static const int weights[] = {4, 3, 2, 1};
        for (int k = 0; k < 4; k++) {
            std::string tok;
            for (int tries = 0; tries < 8; tries++) {
                tok = pickDurationToken(rng, cfg.bpm, prof.stepSeconds * (float)(k + 1) * 0.5f, 0.28f);
                bool dup = false;
                for (auto& e : durCandidates) if (e.first == tok) { dup = true; break; }
                if (!dup) break;
            }
            durCandidates.push_back({tok, weights[k]});
        }
    }
    std::shuffle(durCandidates.begin(), durCandidates.end(), rng);

    std::string tStr;
    for (size_t i = 0; i < durCandidates.size(); i++) {
        std::string item = durCandidates[i].first +
            (durCandidates[i].second > 1 ? ":" + std::to_string(durCandidates[i].second) : "");
        if (!tStr.empty() &&
            tStr.size() + 1 + item.size() > (size_t)cfg.listFieldMaxChars) break;
        if (!tStr.empty()) tStr += ",";
        tStr += item;
    }
    durationPoolOut = tStr;
}

// =======================================================================
// Generic generator (Melodic / Ambient / Complex)
// =======================================================================
// Topology: Hamiltonian cycle + probabilistic shortcuts (ergodic graph).
inline void generateRules(std::mt19937& rng, GenStyle style,
                          const GeneratorConfig& cfg,
                          std::vector<std::string>& rulesOut) {
    rulesOut.assign(cfg.numFields, "");

    GenProfile prof = getProfileForStyle(style);

    // ---- Distinct initiators rooted in the scale -------------
    std::vector<int> degreeBase = {1, 3, 5, 2, 4, 7, 8, -2, 6, -1};
    std::vector<int> pickedGrades;
    pickedGrades.push_back(1); // Rule 1 is always the tonic (degree 1)

    std::vector<int> poolForRest(degreeBase.begin() + 1, degreeBase.end());
    std::shuffle(poolForRest.begin(), poolForRest.end(), rng);
    for (int i = 0; i < cfg.numFields - 1; i++) {
        int g = std::max(cfg.gradeMin, std::min(cfg.gradeMax, poolForRest[i]));
        pickedGrades.push_back(g);
    }

    // Tempo-aware duration helpers (see pickDurationToken).
    auto durTok = [&](float mul) {
        return pickDurationToken(rng, cfg.bpm, prof.stepSeconds * mul, 0.30f);
    };

    struct InitiatorDef { int grade; std::string durText; };
    std::vector<InitiatorDef> initiators(cfg.numFields);
    for (int i = 0; i < cfg.numFields; i++) {
        initiators[i] = { pickedGrades[i], durTok(i == 0 ? 1.0f : 0.75f) };
    }

    // ---- Directed graph: Hamiltonian cycle ------------------------
    std::vector<int> order(cfg.numFields);
    for (int i = 0; i < cfg.numFields; i++) order[i] = i;
    std::shuffle(order.begin() + 1, order.end(), rng);

    std::vector<int> cycleNext(cfg.numFields);
    for (int i = 0; i < cfg.numFields; i++) {
        int cur = order[i];
        int nxt = order[(i + 1) % cfg.numFields];
        cycleNext[cur] = nxt;
    }

    std::uniform_real_distribution<float> prob(0.f, 1.f);
    std::uniform_int_distribution<int> stepsDist(prof.minSteps, prof.maxSteps);
    std::uniform_int_distribution<int> offsetDist(1, 2);

// ---- Melodic contour -----------------------------------------
// Degree walker with interval weights: combined movement
// (-1/+1) favored over jumps, persistence of direction and
// mandatory recovery after a large jump. The first fixed degree
// of the body is adjusted to the nearest chord tone (1/3/5/8),
// so that each phrase starts consonant with the tonic.
    const int CHORD_TONES[4] = {1, 3, 5, 8};
    auto nearestChordTone = [&](int g) {
        int best = CHORD_TONES[0], bd = INT_MAX;
        for (int c : CHORD_TONES) {
            int d = std::abs(c - g);
            if (d < bd || (d == bd && c < best)) { bd = d; best = c; }
        }
        return best;
    };

    struct IntervalW { int iv; float w; };
    auto pickInterval = [&](int& dir, int prevInt) -> int {
        static const IntervalW base[] = {
            {-1, 6.f}, {1, 6.f}, {-2, 3.f}, {2, 3.f}, {-3, 1.f}, {3, 1.f},
            {-4, 0.6f}, {4, 0.6f}, {-7, 0.4f}, {7, 0.4f}};
        const size_t N = sizeof(base) / sizeof(base[0]);
        float ws[N];
        float tot = 0;
        for (size_t k = 0; k < N; k++) {
            float w = base[k].w;
            if (std::abs(prevInt) >= 4 && std::abs(base[k].iv) > 2)
                w = 0.f; // after a jump, only joint degrees (recovery)
            if (dir != 0 && ((base[k].iv > 0) == (dir > 0)))
                w *= 1.6f; // persistencia de direccion
            ws[k] = w;
            tot += w;
        }
        std::uniform_real_distribution<float> dist(0.f, tot);
        float r = dist(rng);
        float acc = 0;
        size_t sel = 0;
        for (; sel + 1 < N; sel++) {
            acc += ws[sel];
            if (r <= acc) break;
        }
        int iv = base[sel].iv;
        dir = (iv > 0) ? 1 : -1;
        return iv;
    };

    for (int i = 0; i < cfg.numFields; i++) {
        bool valid = false;
        int attempts = 0;
        std::string finalRule;

        while (!valid && attempts < 20) {
            attempts++;
            // State of the contour and rhythmic cell: fresh per attempt so that
            // each candidate line is self-sufficient.
            int contourCur = initiators[i].grade;
            int contourDir = 0;
            int prevIntv = 0;
            bool snappedToChord = false;

            // Motif rhythm: a short cell of tempo-aware durations, reused
            // across the phrase so the line has a groove instead of noise.
            // Multipliers lean long so the line breathes instead of stuttering.
            int cellLen = 1 + (int)(rng() % 3);
            std::string cell[3];
            for (int c = 0; c < cellLen; c++) cell[c] = durTok(0.75f + 0.55f * (float)c);

            std::string line = std::to_string(initiators[i].grade) + "," +
                               initiators[i].durText + " -> ";

            // A A B A phrase shape over a base length, with light variation.
            // At least 2 steps per phrase: a 1-step phrase repeated is just the
            // same note hammered 4 times.
            int baseSteps = std::max(2, stepsDist(rng));
            int totalSteps = baseSteps * 4;
            bool rUsed = false;
            bool listUsed = false;
            bool lastWasRest = false;
            std::vector<std::string> stepTokens;
            std::vector<std::string> gradeToks; // grade part of each step (glide check)
            std::vector<bool> glideFlags;
            std::vector<std::string> motifA; // first phrase, replayed verbatim
            bool fixedOnly = true;          // safe for a real *N repeat
            std::string prevGradeStr;       // anti "stuck step" tracking

            // Ambient: one occasional very long tone (8 or 16 beats) per rule.
            int longAt = -1;
            std::string longTok;
            if (style == STYLE_AMBIENT && prob(rng) < 0.40f) {
                longAt = (int)(rng() % (unsigned)totalSteps);
                longTok = (prob(rng) < 0.7f) ? "8" : "16";
            }

            for (int s = 0; s < totalSteps; s++) {
                int pos = s % baseSteps;
                int phrase = s / baseSteps; // 0=A 1=A' 2=B 3=A''
                bool replayA = (phrase == 1 || phrase == 3) && !motifA.empty();
                float pG = prob(rng);
                std::string gStr;

                if (replayA && pos < (int)motifA.size()) {
                    // Repeat the A phrase (sometimes transposed a little).
                    gStr = motifA[pos];
                } else if (pos == 0) {
                    // Downbeat of each phrase: anchor on a chord tone.
                    if (!snappedToChord || phrase == 2) {
                        contourCur = nearestChordTone(contourCur);
                        snappedToChord = true;
                    }
                    gStr = std::to_string(contourCur);
                } else if (pG < prof.restProb * ((pos == baseSteps - 1) ? 2.5f : 1.f) && !lastWasRest) {
                    // Rests are more likely at the end of a phrase, where they
                    // read as breathing instead of a dropped note.
                    gStr = "s";
                } else if (pG < prof.restProb + prof.rProb) {
                    gStr = "r";
                    rUsed = true;
                } else if (rUsed && pG < prof.restProb + prof.rProb + prof.kProb) {
                    if (prob(rng) < 0.4f) gStr = "k+" + std::to_string(offsetDist(rng));
                    else if (prob(rng) < 0.2f) gStr = "k-" + std::to_string(offsetDist(rng));
                    else gStr = "k";
                } else if (listUsed && pG < prof.restProb + prof.rProb + prof.kProb + prof.lProb) {
                    gStr = "l";
                } else if (pG < prof.restProb + prof.rProb + prof.kProb +
                                    prof.lProb + prof.listProb) {
                    int c1 = pickedGrades[rng() % pickedGrades.size()];
                    int c2 = pickedGrades[rng() % pickedGrades.size()];
                    if (c1 == c2) c2 = (c1 == 1 ? 5 : 1);
                    gStr = "<" + std::to_string(c1) + "," + std::to_string(c2) + ">";
                    listUsed = true;
                } else {
                    // Contour walker: mostly stepwise, recovering after jumps.
                    int iv = pickInterval(contourDir, prevIntv);
                    prevIntv = iv;
                    contourCur = std::max(cfg.gradeMin,
                              std::min(cfg.gradeMax, contourCur + iv));
                    gStr = std::to_string(contourCur);
                }

                // Anti "stuck step": two identical fixed notes in a row sound
                // like a machine gun (and make '^' glide a no-op). Nudge away.
                bool isFixedNote = !gStr.empty() &&
                    (isdigit((unsigned char)gStr[0]) || gStr[0] == '-');
                if (isFixedNote && gStr == prevGradeStr && prob(rng) < 0.9f) {
                    int g = std::stoi(gStr);
                    int dir = (rng() & 1u) ? 1 : -1;
                    int ng = g + dir;
                    if (ng < cfg.gradeMin || ng > cfg.gradeMax) ng = g - dir;
                    ng = std::max(cfg.gradeMin, std::min(cfg.gradeMax, ng));
                    if (ng != g) { gStr = std::to_string(ng); contourCur = ng; }
                }
                prevGradeStr = gStr;

                lastWasRest = (gStr == "s");
                if (phrase == 0) motifA.push_back(gStr);
                if (gStr.find_first_of("rkl<") != std::string::npos) fixedOnly = false;

                // Duration: reuse the motif cell, with a rest given a beat.
                // Ambient reserves one step for a very long tone (8/16).
                std::string dStr;
                if (s == longAt && !lastWasRest) dStr = longTok;
                else if (lastWasRest) dStr = durTok(style == STYLE_AMBIENT ? 1.3f : 1.0f);
                else dStr = cell[pos % cellLen];
                if (dStr.find_first_of("rkl<") != std::string::npos) fixedOnly = false;

                stepTokens.push_back(gStr + "," + dStr);
                gradeToks.push_back(gStr);
                bool canGlide = (!lastWasRest && s < totalSteps - 1 &&
                                 prob(rng) < prof.glideProb);
                glideFlags.push_back(canGlide);
            }

            // A glide between identical grades does nothing: drop those flags.
            for (size_t s = 0; s + 1 < gradeToks.size(); s++) {
                if (glideFlags[s] && gradeToks[s] == gradeToks[s + 1]) glideFlags[s] = false;
            }

            // Fit within the field: keep whole phrases from the start (so the
            // A A B A shape survives as A A or A A B), trimming the tail.
            {
                size_t budget = (size_t)cfg.ruleFieldMaxChars;
                size_t exitGuess = 16; // room for " -> exit,dup *4" below
                size_t used = line.size() + exitGuess;
                size_t keep = 0;
                for (size_t s = 0; s < stepTokens.size(); s++) {
                    used += stepTokens[s].size() + 1;
                    if (used > budget) break;
                    keep = s + 1;
                }
                if (keep < stepTokens.size()) {
                    stepTokens.resize(keep);
                    gradeToks.resize(keep);
                    glideFlags.resize(keep);
                }
                if (stepTokens.empty()) { attempts = 20; break; }
            }

            // Glide
            for (size_t s = 0; s < stepTokens.size(); s++) {
                line += stepTokens[s];
                if (s + 1 < stepTokens.size()) {
                    line += (glideFlags[s] ? "^" : " ");
                }
            }

            // Output routing step: one explicit exit into the next rule of
            // the cycle. A branch shortcut is only taken occasionally so the
            // progression stays perceivable.
            int targetMain = cycleNext[i];
            int targetBranch = 0;
            if (targetBranch == targetMain) targetBranch = order[(i + 3) % cfg.numFields];
            std::string exitStep;
            if (prob(rng) < prof.branchExitProb * 0.5f && i != targetMain &&
                initiators[targetMain].grade != initiators[targetBranch].grade) {
                exitStep = "<" + std::to_string(initiators[targetMain].grade) + ":3," +
                           std::to_string(initiators[targetBranch].grade) + ":1>," +
                           initiators[targetMain].durText;
            } else {
                exitStep = std::to_string(initiators[targetMain].grade) + "," +
                           initiators[targetMain].durText;
            }

            if (!stepTokens.empty()) {
                line += (glideFlags.empty() || !glideFlags.back() ? " " : "^");
            }
            line += exitStep;

            // Repetition *N: a true repeat when the body is deterministic; a
            // short variation-repeat otherwise (r/list redraw each pass, which
            // suits the evolving styles).
            if (prob(rng) < prof.repeatProb) {
                int reps;
                if (fixedOnly) reps = (style == STYLE_AMBIENT && prob(rng) < 0.5f) ? 4 : 2;
                else reps = 2;
                line += " *" + std::to_string(reps);
            }

            // Validate length and syntax
            if (line.size() <= (size_t)cfg.ruleFieldMaxChars) {
                lsys::RuleTable testTable;
                std::string err;
                if (lsys::parseRuleLine(line, testTable, err)) {
                    finalRule = line;
                    valid = true;
                }
            }
        }

        if (!valid) {
            int targetMain = cycleNext[i];
            finalRule = std::to_string(initiators[i].grade) + "," +
                        initiators[i].durText + " -> " +
                        std::to_string(initiators[targetMain].grade) + "," +
                        initiators[targetMain].durText;
        }

        rulesOut[i] = finalRule;
    }
}

// =======================================================================
// Acid / Techno generator
// =======================================================================
// Groove, repetition, hypnotic loops and loop closure with '=T'.
// Rules are chained together via weighted home/destination outputs:
// sticky but with guaranteed escape.
inline void generateAcidRules(std::mt19937& rng,
                              const GeneratorConfig& cfg,
                              std::vector<std::string>& rulesOut,
                              std::string& gradePoolOut,
                              std::string& durationPoolOut) {
    rulesOut.assign(cfg.numFields, "");

    // Fixed pools, tuned for acid.
    gradePoolOut = "1:6,5:3,3:2,8:2";
    durationPoolOut = "1/4:8,1/2:2";

// Detect if the fill syntax '=T' is available.
// If not, use fixed output durations.
    bool canUseFill = false;
    {
        lsys::RuleTable testTable;
        std::string err;
        canUseFill = lsys::parseRuleLine("1,1 -> 1,=1", testTable, err);
    }

    auto clampGrade = [&](int g) {
        return std::max(cfg.gradeMin, std::min(cfg.gradeMax, g));
    };

   
    std::vector<int> grades;
    std::vector<int> preferred = {
        1, 5, 3, 8, 2, 7, -1, 4, 6, -2, 9, 11, 10, 12
    };
    for (int g : preferred) {
        int cg = clampGrade(g);
        if (std::find(grades.begin(), grades.end(), cg) == grades.end()) {
            grades.push_back(cg);
        }
        if ((int)grades.size() == cfg.numFields) break;
    }
    // If the Degree range is very small, fill gaps.
    for (int g = cfg.gradeMin;
         g <= cfg.gradeMax && (int)grades.size() < cfg.numFields; g++) {
        if (std::find(grades.begin(), grades.end(), g) == grades.end()) {
            grades.push_back(g);
        }
    }
    while ((int)grades.size() < cfg.numFields) {
        grades.push_back(grades.empty() ? 1 : grades.back());
    }

    //-----------Transitions -------------------------
    std::vector<int> order(cfg.numFields);
    for (int i = 0; i < cfg.numFields; i++) order[i] = i;
    std::shuffle(order.begin() + 1, order.end(), rng);

    std::vector<int> cycleNext(cfg.numFields);
    for (int i = 0; i < cfg.numFields; i++) {
        cycleNext[order[i]] = order[(i + 1) % cfg.numFields];
    }

// ---- Short hypnotic patterns --------------------------------
// H = "home" degree of this rule. Each pattern uses at most one 'r'.
    static const std::vector<std::vector<std::string>> patterns1 = {
        {"H", "H"},
        {"H", "H", "H"},
        {"H", "r"},
        {"H", "r", "k"},
        {"H", "r", "H"},
        {"H", "s", "r"}
    };

    static const std::vector<std::vector<std::string>> patterns2 = {
        {"H", "H", "H", "H"},
        {"H", "H", "r", "k"},
        {"H", "r", "k", "H"},
        {"H", "r", "k+1", "k"},
        {"H", "s", "r", "k"}
    };

    std::uniform_real_distribution<float> prob(0.f, 1.f);
    std::uniform_int_distribution<size_t> pick1(0, patterns1.size() - 1);
    std::uniform_int_distribution<size_t> pick2(0, patterns2.size() - 1);

    for (int i = 0; i < cfg.numFields; i++) {
        int home = grades[i];
        std::string homeStr = std::to_string(home);

// Most acid rules work better at 1 beat.
// Some at 2 beats add phrase variation.
        std::string fillTarget = (prob(rng) < 0.70f) ? "1" : "2";

// Sticky output with escape": weighted list between home and
// the next in the cycle. Acid degrees are unique per field, so
// the degree identifies the destination rule unambiguously although
// the fill duration may not match the LHS (rescue by degree of the
// motor). Tonic 50/50; rest ~33% stay / ~67% advance.
        int fwdRule = cycleNext[i];
        int targetGrade = grades[fwdRule];
        int gSelf = home;
        bool twoWay = (gSelf != targetGrade);
        int wSelf = 1;
        int wFwd = (i == 0) ? 1 : 2;

        std::string finalRule;
        bool valid = false;

        for (int attempt = 0; attempt < 20 && !valid; attempt++) {
            std::vector<std::string> pattern =
                (fillTarget == "1") ? patterns1[pick1(rng)] : patterns2[pick2(rng)];

            std::string line = homeStr + ",1/4 -> ";

            for (size_t s = 0; s < pattern.size(); s++) {
                std::string tok = pattern[s];
                if (tok == "H") tok = homeStr;

                bool curIsRest = (pattern[s] == "s");
                bool nextIsRest = (s + 1 < pattern.size() && pattern[s + 1] == "s");

                // Almost always 1/4. For 2-beat loops, sometimes 1/2.
                std::string dur = "1/4";
                if (fillTarget == "2" && !curIsRest && prob(rng) < 0.18f) {
                    dur = "1/2";
                }

                line += tok + "," + dur;

                if (s + 1 < pattern.size()) {
                    bool glide = !curIsRest && !nextIsRest && prob(rng) < 0.35f;
                    line += glide ? "^" : " ";
                } else {
                    // Optional glide to the exit/fill step.
                    bool glideToExit = !curIsRest && prob(rng) < 0.25f;
                    line += glideToExit ? "^" : " ";
                }
            }

            // Exit step.
            // If '=T' is available, completes the loop and routes by degree
            // (weighted home/destination list); if not, fixed duration 1/4.
            std::string exitGrades = twoWay
                ? "<" + homeStr + ":" + std::to_string(wSelf) + "," +
                  std::to_string(targetGrade) + ":" + std::to_string(wFwd) + ">"
                : homeStr;
            std::string exitStep;
            if (canUseFill) {
                exitStep = exitGrades + ",=" + fillTarget;
            } else {
                exitStep = exitGrades + ",1/4";
            }
            line += exitStep;

            // Repetitions: long for the groove, but without burying the
            // progression of the cycle.
            int reps;
            float pr = prob(rng);
            if (fillTarget == "1") reps = (pr < 0.30f) ? 4 : 8;
            else reps = (pr < 0.50f) ? 4 : 8;
            line += " *" + std::to_string(reps);

            if (line.size() <= (size_t)cfg.ruleFieldMaxChars) {
                lsys::RuleTable testTable;
                std::string err;
                if (lsys::parseRuleLine(line, testTable, err)) {
                    finalRule = line;
                    valid = true;
                }
            }
        }

        
        if (!valid) {
            std::string line = homeStr + ",1/4 -> " + homeStr + ",1/4 r,1/4 ";
            if (canUseFill) {
                line += std::to_string(targetGrade) + ",=" + fillTarget;
            } else {
                line += std::to_string(targetGrade) + ",1/4";
            }
            line += " *8";
            finalRule = line;
        }

        rulesOut[i] = finalRule;
    }
}

// Main orchestrator
// =======================================================================
// Entry point for the module: resolves the seed, generates pools
// and rules according to style, and returns everything in a GeneratedRuleSet.
inline GeneratedRuleSet generateAll(GenStyle style,
                                    std::string& seedText,
                                    const GeneratorConfig& cfg) {
    GeneratedRuleSet result;
    uint32_t seed = resolveSeed(seedText);
    std::mt19937 rng(seed);

    if (style == STYLE_ACID_TECHNO) {
        generateAcidRules(rng, cfg, result.rules,
                          result.gradePool, result.durationPool);
        // Acid keeps its hand-tuned 16th-note groove. Its 1/4 steps are only
        // rescaled to hold a roughly constant real-time density when the clock
        // is far from 120 BPM; at 120 BPM the token stays exactly 1/4, so the
        // pattern is unchanged at the reference tempo.
        std::string scaled = nearestDurationToken(cfg.bpm, 0.125f);
        if (scaled != "1/4") {
            for (auto& rule : result.rules) {
                size_t p;
                while ((p = rule.find(",1/4")) != std::string::npos)
                    rule.replace(p, 4, "," + scaled);
            }
        }
    } else {
        generatePools(rng, style, cfg, result.gradePool, result.durationPool);
        generateRules(rng, style, cfg, result.rules);
    }

    return result;
}

} // namespace lgen