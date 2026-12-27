#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

struct Roots96Params {
    float grind = 6.5f;
    float thump = 6.0f;
    float bite = 5.5f;
    float clank = 5.0f;
    float midRoar = 4.5f;
    float tight = 5.5f;
    float preampGain = 6.5f;
    float inputTrim = 5.0f;
    float headroom = 4.5f;
    float bass = 6.0f;
    float mid = 4.0f;
    float treble = 6.0f;
    float presence = 6.0f;
    float lowMidCut = 5.5f;
    float gateThresh = 3.5f;
    float gateRelease = 2.5f;
    float output = 5.5f;

    int channel = 0;         // 0 = JUNGLE, 1 = RAGE
    int boostEnable = 1;     // 0/1
    int boostCharacter = 3;  // 0..3
    float boostDrive = 4.0f;
    float boostLevel = 4.5f;
    float boostTone = 5.5f;
    float ampSag = 4.5f;
    float air = 4.5f;
    int precisionAttack = 2; // 0..5
    int power = 1;           // 0/1

    int wahEnable = 0;
    float wahSens = 6.5f;
    float wahPeak = 7.0f;
    float wahMix = 8.0f;

    int octaveEnable = 0;
    int pitchEnable = 0;
    float pitchSens = 7.0f;
    float pitchDepth = 6.5f;
};

class Roots96Dsp {
public:
    static constexpr int kPitchBufSize = 8192;
    static constexpr int kOctWin = 2048;
    static constexpr int kPsWin = 1536;

    Roots96Dsp() {
        pBufL.assign(kPitchBufSize, 0.0f);
        pBufR.assign(kPitchBufSize, 0.0f);
        psBufL.assign(kPitchBufSize, 0.0f);
        psBufR.assign(kPitchBufSize, 0.0f);
        prepare(48000.0);
    }

    void prepare(double sampleRate) {
        sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
        meterAtt = std::exp(-1.0f / static_cast<float>(sr * 0.012));
        meterRel = std::exp(-1.0f / static_cast<float>(sr * 0.220));
        reset();
    }

    void reset() {
        hpL = hpR = tightL = tightR = 0.0f;
        wahEnv = wahLpL = wahBpL = wahHpL = wahLpR = wahBpR = wahHpR = 0.0f;
        pWrite = 0; pPhase = 0.0f;
        psWrite = 0; psPhase = 0.0f; psEnv = 0.0f;
        std::fill(pBufL.begin(), pBufL.end(), 0.0f);
        std::fill(pBufR.begin(), pBufR.end(), 0.0f);
        std::fill(psBufL.begin(), psBufL.end(), 0.0f);
        std::fill(psBufR.begin(), psBufR.end(), 0.0f);

        boostLowL = boostLowR = boostMidL = boostMidR = boostHighL = boostHighR = 0.0f;
        bassL = bassR = midLowL = midLowR = midHighL = midHighR = 0.0f;
        low180L = low180R = low450L = low450R = 0.0f;
        biteLowL = biteLowR = biteHighL = biteHighR = 0.0f;
        edgeLowL = edgeLowR = edgeHighL = edgeHighR = 0.0f;
        airL = airR = 0.0f;
        gateEnv = 0.0f; gateGain = 1.0f;
        compEnv = 0.0f; compGain = 1.0f;
        sagEnv = 0.0f; sagGain = 1.0f;
        tube1Meter = tube2Meter = tube3Meter = tube4Meter = 0.0f;
    }

    void processBlock(float* left, float* right, int numSamples, const Roots96Params& p) {
        const float pi = 3.14159265358979323846f;
        const bool powerOn = p.power != 0;
        const bool wahOn = p.wahEnable != 0;
        const bool octaveOn = p.octaveEnable != 0;
        const bool pitchDynOn = p.pitchEnable != 0;

        const float wahSens = p.wahSens * 0.1f;
        const float wahPeak = p.wahPeak * 0.1f;
        const float wahMix = p.wahMix * 0.1f;
        const float wahDamp = std::clamp(0.42f - wahPeak * 0.28f, 0.11f, 0.55f);
        const float wahEnvAtt = std::exp(-1.0f / static_cast<float>(std::max(0.001f, 0.014f - wahSens * 0.011f) * sr));
        const float wahEnvRel = std::exp(-1.0f / static_cast<float>(std::max(0.025f, 0.240f - wahSens * 0.140f) * sr));

        const float pitchSens = p.pitchSens * 0.1f;
        const float pitchDepth = p.pitchDepth * 0.1f;
        const float psEnvAtt = std::exp(-1.0f / static_cast<float>(std::max(0.001f, 0.011f - pitchSens * 0.0085f) * sr));
        const float psEnvRel = std::exp(-1.0f / static_cast<float>(std::max(0.020f, 0.190f - pitchSens * 0.115f) * sr));

        const float jWeight = (p.channel == 0) ? 1.0f : 0.0f;
        const float rWeight = (p.channel == 1) ? 1.0f : 0.0f;

        const float p9 = p.preampGain * 3.0f;
        const float p10 = -12.0f + p.inputTrim * 2.4f;
        const float p11 = p.headroom * 10.0f;
        const float p12 = -12.0f + p.bass * 2.4f;
        const float p13 = -12.0f + p.mid * 2.4f;
        const float p14 = -12.0f + p.treble * 2.4f;
        const float p16 = -12.0f + p.lowMidCut * 1.8f;
        const float p17 = -80.0f + p.gateThresh * 6.0f;
        const float p18 = 10.0f + p.gateRelease * 49.0f;
        const float p19 = -24.0f + p.output * 3.0f;

        const float grind = p.grind * 0.1f;
        const float thump = p.thump * 0.1f;
        const float bite = p.bite * 0.1f;
        const float clank = p.clank * 0.1f;
        const float midRoar = p.midRoar * 0.1f;
        const float tight = p.tight * 0.1f;
        const float presence = p.presence * 0.1f;
        const float airAmount = p.air * 0.1f;
        const float sagAmount = p.ampSag * 0.1f;

        const float inputGain = db2lin(p10);
        const float preGain = db2lin(p9) * 0.16f;
        const float outputGain = db2lin(p19);
        const float bassGain = db2lin(p12);
        const float midGain = db2lin(p13);
        const float trebleGain = db2lin(p14);
        const float lowMidGain = db2lin(p16);
        const float headroom = 1.65f - p11 * 0.0065f;

        const float boostDrive = p.boostDrive * 0.1f;
        const float boostLevel = db2lin(p.boostLevel * 1.8f);
        const float boostTone = p.boostTone * 0.1f;
        const float boostMix = 0.50f;
        const float boostCompression = 0.35f;

        static constexpr float kAtkHz[6] = { 150.f, 260.f, 380.f, 510.f, 650.f, 800.f };
        const float atkHz = kAtkHz[std::clamp(p.precisionAttack, 0, 5)];

        const float hpC = std::exp(-2.0f * pi * 110.0f / static_cast<float>(sr));
        const float tightC = std::exp(-2.0f * pi * 125.0f / static_cast<float>(sr));
        const float boostLowC = (p.boostCharacter == 3)
            ? std::exp(-2.0f * pi * atkHz / static_cast<float>(sr))
            : std::exp(-2.0f * pi * (90.0f + 0.55f * 180.0f) / static_cast<float>(sr));
        const float boostMidC = std::exp(-2.0f * pi * 900.0f / static_cast<float>(sr));
        const float boostHighC = std::exp(-2.0f * pi * 3500.0f / static_cast<float>(sr));

        const float bassC = std::exp(-2.0f * pi * 130.0f / static_cast<float>(sr));
        const float midLowC = std::exp(-2.0f * pi * 250.0f / static_cast<float>(sr));
        const float midHighC = std::exp(-2.0f * pi * 1800.0f / static_cast<float>(sr));
        const float low180C = std::exp(-2.0f * pi * 180.0f / static_cast<float>(sr));
        const float low450C = std::exp(-2.0f * pi * 450.0f / static_cast<float>(sr));
        const float biteLowC = std::exp(-2.0f * pi * 1800.0f / static_cast<float>(sr));
        const float biteHighC = std::exp(-2.0f * pi * 2600.0f / static_cast<float>(sr));
        const float edgeLowC = std::exp(-2.0f * pi * 3000.0f / static_cast<float>(sr));
        const float edgeHighC = std::exp(-2.0f * pi * 4500.0f / static_cast<float>(sr));
        const float airC = std::exp(-2.0f * pi * 6000.0f / static_cast<float>(sr));

        const float gateAttack = std::exp(-1.0f / static_cast<float>(0.003 * sr));
        const float gateReleaseC = std::exp(-1.0f / static_cast<float>(p18 * 0.001 * sr));
        const float gateOpen = std::exp(-1.0f / static_cast<float>(0.003 * sr));
        const float gateClose = std::exp(-1.0f / static_cast<float>(0.015 * sr));
        const float compAttack = std::exp(-1.0f / static_cast<float>(0.005 * sr));
        const float compRelease = std::exp(-1.0f / static_cast<float>(0.100 * sr));
        const float sagAttack = std::exp(-1.0f / static_cast<float>(0.010 * sr));
        const float sagRelease = std::exp(-1.0f / static_cast<float>(0.140 * sr));

        const float rootDrive = 1.15f + grind * 0.75f;
        const float rageDrive = 1.25f + grind * 1.05f;
        const float gateThreshLin = db2lin(p17);

        for (int n = 0; n < numSamples; ++n) {
            if (!powerOn) {
                tube1Meter *= meterRel; tube2Meter *= meterRel;
                tube3Meter *= meterRel; tube4Meter *= meterRel;
                wahEnv *= 0.98f; psEnv *= 0.98f;
                continue;
            }

            float L = left[n] * inputGain;
            float R = right ? right[n] * inputGain : L;

            if (pitchDynOn) {
                const float psDet = std::max(std::abs(L), std::abs(R)) * (1.1f + pitchSens * 5.2f);
                psEnv = (psDet > psEnv) ? (psEnv * psEnvAtt + psDet * (1.0f - psEnvAtt))
                                        : (psEnv * psEnvRel + psDet * (1.0f - psEnvRel));
                const float psHardness = std::pow(std::clamp(psEnv, 0.0f, 1.0f), 0.65f) * pitchDepth;
                const float psRatio = std::pow(2.0f, (-psHardness * 12.0f) / 12.0f);
                const float psRate = (1.0f - psRatio) / static_cast<float>(kPsWin);

                psBufL[psWrite] = L; psBufR[psWrite] = R;
                float psPh2 = psPhase + 0.5f;
                if (psPh2 >= 1.0f) psPh2 -= 1.0f;
                const float psW1 = 0.5f * (1.0f - std::cos(2.0f * pi * psPhase));
                const float psW2 = 0.5f * (1.0f - std::cos(2.0f * pi * psPh2));
                const float psOutL = softSat(readBuf(psBufL, static_cast<float>(psWrite) - psPhase * kPsWin) * psW1
                                           + readBuf(psBufL, static_cast<float>(psWrite) - psPh2 * kPsWin) * psW2)
                                   * (1.0f + psHardness * 2.2f);
                const float psOutR = softSat(readBuf(psBufR, static_cast<float>(psWrite) - psPhase * kPsWin) * psW1
                                           + readBuf(psBufR, static_cast<float>(psWrite) - psPh2 * kPsWin) * psW2)
                                   * (1.0f + psHardness * 2.2f);
                const float psBlend = std::min(0.85f, psHardness * 0.85f);
                L = L * (1.0f - psBlend) + psOutL * psBlend;
                R = R * (1.0f - psBlend) + psOutR * psBlend;

                psPhase += psRate;
                while (psPhase < 0.0f) psPhase += 1.0f;
                while (psPhase >= 1.0f) psPhase -= 1.0f;
                psWrite = (psWrite + 1) % kPitchBufSize;
            } else {
                psEnv *= 0.98f;
            }

            if (octaveOn) {
                const float pRate = (1.0f - 0.5f) / static_cast<float>(kOctWin);
                pBufL[pWrite] = L; pBufR[pWrite] = R;
                float ph2 = pPhase + 0.5f;
                if (ph2 >= 1.0f) ph2 -= 1.0f;
                const float w1 = 0.5f * (1.0f - std::cos(2.0f * pi * pPhase));
                const float w2 = 0.5f * (1.0f - std::cos(2.0f * pi * ph2));
                const float octL = readBuf(pBufL, static_cast<float>(pWrite) - pPhase * kOctWin) * w1
                                 + readBuf(pBufL, static_cast<float>(pWrite) - ph2 * kOctWin) * w2;
                const float octR = readBuf(pBufR, static_cast<float>(pWrite) - pPhase * kOctWin) * w1
                                 + readBuf(pBufR, static_cast<float>(pWrite) - ph2 * kOctWin) * w2;
                L = L * 0.76f + octL * 0.24f;
                R = R * 0.76f + octR * 0.24f;

                pPhase += pRate;
                while (pPhase < 0.0f) pPhase += 1.0f;
                while (pPhase >= 1.0f) pPhase -= 1.0f;
                pWrite = (pWrite + 1) % kPitchBufSize;
            }

            updateMeter(tube1Meter, std::max(std::abs(L), std::abs(R)));

            const float det = std::max(std::abs(L), std::abs(R));
            gateEnv = (det > gateEnv) ? (gateEnv * gateAttack + det * (1.0f - gateAttack))
                                      : (gateEnv * gateReleaseC + det * (1.0f - gateReleaseC));
            gateGain = (gateEnv > gateThreshLin) ? (gateGain * gateOpen + (1.0f - gateOpen))
                                                 : (gateGain * gateClose);
            L *= gateGain; R *= gateGain;

            hpL = hpL * hpC + L * (1.0f - hpC);
            hpR = hpR * hpC + R * (1.0f - hpC);
            L -= hpL; R -= hpR;

            if (wahOn) {
                const float wDet = std::max(std::abs(L), std::abs(R)) * (1.2f + wahSens * 4.5f);
                wahEnv = (wDet > wahEnv) ? (wahEnv * wahEnvAtt + wDet * (1.0f - wahEnvAtt))
                                         : (wahEnv * wahEnvRel + wDet * (1.0f - wahEnvRel));
                const float wahFreq = 420.0f + std::pow(std::clamp(wahEnv, 0.0f, 1.0f), 0.72f) * 2130.0f;
                const float wahF = 2.0f * std::sin(pi * std::min(wahFreq, static_cast<float>(sr) * 0.35f) / static_cast<float>(sr));

                wahHpL = L - wahLpL - wahDamp * wahBpL; wahBpL += wahF * wahHpL; wahLpL += wahF * wahBpL;
                wahHpR = R - wahLpR - wahDamp * wahBpR; wahBpR += wahF * wahHpR; wahLpR += wahF * wahBpR;
                L = L * (1.0f - wahMix) + softSat(wahBpL * (2.2f + wahPeak * 2.4f)) * wahMix;
                R = R * (1.0f - wahMix) + softSat(wahBpR * (2.2f + wahPeak * 2.4f)) * wahMix;
            } else {
                wahEnv *= 0.98f;
            }

            if (p.boostEnable != 0) {
                const float dryL = L, dryR = R;
                boostLowL = boostLowL * boostLowC + L * (1.0f - boostLowC);
                boostLowR = boostLowR * boostLowC + R * (1.0f - boostLowC);
                boostMidL = boostMidL * boostMidC + L * (1.0f - boostMidC);
                boostMidR = boostMidR * boostMidC + R * (1.0f - boostMidC);
                boostHighL = boostHighL * boostHighC + L * (1.0f - boostHighC);
                boostHighR = boostHighR * boostHighC + R * (1.0f - boostHighC);

                float shapeL = 0.0f, shapeR = 0.0f;
                if (p.boostCharacter == 0) {
                    shapeL = L - boostLowL * 0.65f + (boostMidL - boostLowL) * 0.45f;
                    shapeR = R - boostLowR * 0.65f + (boostMidR - boostLowR) * 0.45f;
                } else if (p.boostCharacter == 1) {
                    shapeL = L - boostLowL * 0.40f + (boostHighL - boostMidL) * 0.25f;
                    shapeR = R - boostLowR * 0.40f + (boostHighR - boostMidR) * 0.25f;
                } else if (p.boostCharacter == 2) {
                    shapeL = L - boostLowL * 0.75f + (boostHighL - boostMidL) * 0.40f;
                    shapeR = R - boostLowR * 0.75f + (boostHighR - boostMidR) * 0.40f;
                } else {
                    shapeL = (L - boostLowL * 0.92f) + (boostHighL - boostMidL) * (0.25f + boostTone * 0.45f);
                    shapeR = (R - boostLowR * 0.92f) + (boostHighR - boostMidR) * (0.25f + boostTone * 0.45f);
                }

                const float driveAmt = 1.0f + boostDrive * 3.0f;
                const float bL = boostSat(shapeL, p.boostCharacter, driveAmt, boostTone) * boostLevel;
                const float bR = boostSat(shapeR, p.boostCharacter, driveAmt, boostTone) * boostLevel;
                L = dryL * (1.0f - boostMix) + bL * boostMix;
                R = dryR * (1.0f - boostMix) + bR * boostMix;
            }

            updateMeter(tube2Meter, std::max(std::abs(L), std::abs(R)));

            tightL = tightL * tightC + L * (1.0f - tightC);
            tightR = tightR * tightC + R * (1.0f - tightC);
            L -= tightL * tight * 0.68f;
            R -= tightR * tight * 0.68f;

            L *= preGain * headroom;
            R *= preGain * headroom;

            const float rootL = rootsSat(rootsSat(L * rootDrive) * 1.45f);
            const float rootR = rootsSat(rootsSat(R * rootDrive) * 1.45f);
            const float rageL = rageSat(rageSat(L * rageDrive) * 1.25f);
            const float rageR = rageSat(rageSat(R * rageDrive) * 1.25f);
            L = rootL * jWeight + rageL * rWeight;
            R = rootR * jWeight + rageR * rWeight;

            updateMeter(tube3Meter, std::max(std::abs(L), std::abs(R)));

            const float sagDet = std::max(std::abs(L), std::abs(R));
            sagEnv = (sagDet > sagEnv) ? (sagEnv * sagAttack + sagDet * (1.0f - sagAttack))
                                       : (sagEnv * sagRelease + sagDet * (1.0f - sagRelease));
            L *= 1.0f - sagAmount * 0.20f * sagEnv / (sagEnv + 0.5f);
            R *= 1.0f - sagAmount * 0.20f * sagEnv / (sagEnv + 0.5f);

            const float compDet = std::max(std::abs(L), std::abs(R));
            compEnv = (compDet > compEnv) ? (compEnv * compAttack + compDet * (1.0f - compAttack))
                                        : (compEnv * compRelease + compDet * (1.0f - compRelease));
            L *= 1.0f - boostCompression * 0.20f * compEnv / (compEnv + 0.5f);
            R *= 1.0f - boostCompression * 0.20f * compEnv / (compEnv + 0.5f);

            low180L = low180L * low180C + L * (1.0f - low180C); low180R = low180R * low180C + R * (1.0f - low180C);
            low450L = low450L * low450C + L * (1.0f - low450C); low450R = low450R * low450C + R * (1.0f - low450C);
            L += (low450L - low180L) * (lowMidGain - 1.0f);
            R += (low450R - low180R) * (lowMidGain - 1.0f);

            bassL = bassL * bassC + L * (1.0f - bassC); bassR = bassR * bassC + R * (1.0f - bassC);
            L += bassL * (bassGain - 1.0f); R += bassR * (bassGain - 1.0f);

            midLowL = midLowL * midLowC + L * (1.0f - midLowC); midLowR = midLowR * midLowC + R * (1.0f - midLowC);
            midHighL = midHighL * midHighC + L * (1.0f - midHighC); midHighR = midHighR * midHighC + R * (1.0f - midHighC);
            const float midBandL = midHighL - midLowL, midBandR = midHighR - midLowR;
            L += midBandL * (midGain - 1.0f); R += midBandR * (midGain - 1.0f);

            L += (L - midHighL) * (trebleGain - 1.0f);
            R += (R - midHighR) * (trebleGain - 1.0f);

            L += midBandL * midRoar * 0.65f + bassL * thump * 0.32f;
            R += midBandR * midRoar * 0.65f + bassR * thump * 0.32f;

            biteLowL = biteLowL * biteLowC + L * (1.0f - biteLowC); biteLowR = biteLowR * biteLowC + R * (1.0f - biteLowC);
            biteHighL = biteHighL * biteHighC + L * (1.0f - biteHighC); biteHighR = biteHighR * biteHighC + R * (1.0f - biteHighC);
            L += (biteHighL - biteLowL) * bite * 0.90f; R += (biteHighR - biteLowR) * bite * 0.90f;

            edgeLowL = edgeLowL * edgeLowC + L * (1.0f - edgeLowC); edgeLowR = edgeLowR * edgeLowC + R * (1.0f - edgeLowC);
            edgeHighL = edgeHighL * edgeHighC + L * (1.0f - edgeHighC); edgeHighR = edgeHighR * edgeHighC + R * (1.0f - edgeHighC);
            L += (edgeHighL - edgeLowL) * clank * 0.95f; R += (edgeHighR - edgeLowR) * clank * 0.95f;

            airL = airL * airC + L * (1.0f - airC); airR = airR * airC + R * (1.0f - airC);
            L += (L - airL) * (presence * 0.55f + airAmount * 0.45f);
            R += (R - airR) * (presence * 0.55f + airAmount * 0.45f);

            left[n] = L * outputGain;
            if (right) right[n] = R * outputGain;

            updateMeter(tube4Meter, std::max(std::abs(left[n]), std::abs(right ? right[n] : left[n])));
        }

        meterIn.store(tube1Meter, std::memory_order_relaxed);
        meterBoost.store(tube2Meter, std::memory_order_relaxed);
        meterAmp.store(tube3Meter, std::memory_order_relaxed);
        meterOut.store(tube4Meter, std::memory_order_relaxed);
        meterWah.store(wahOn ? wahEnv : 0.0f, std::memory_order_relaxed);
        meterPs.store(pitchDynOn ? psEnv : 0.0f, std::memory_order_relaxed);
    }

    std::atomic<float> meterIn{0.0f}, meterBoost{0.0f}, meterAmp{0.0f}, meterOut{0.0f}, meterWah{0.0f}, meterPs{0.0f};

private:
    static float db2lin(float db) { return std::exp(db * 0.11512925465f); }
    static float softSat(float x) { return x / (1.0f + std::abs(x) * 0.55f); }

    static float rootsSat(float x) {
        const float a = softSat(x * 1.65f);
        float b = softSat(a * 1.45f);
        b += 0.025f * a * a / (1.0f + a * a);
        return b;
    }

    static float rageSat(float x) {
        const float a = softSat(x * 2.0f);
        float b = softSat(a * 1.8f);
        b += 0.045f * a * a / (1.0f + a * a);
        return b;
    }

    static float boostSat(float x, int mode, float drive, float tone) {
        float a = x * drive;
        if (mode == 0) {
            a = softSat(a * 1.35f);
            return softSat(a * (1.1f + tone * 0.3f));
        }
        if (mode == 1) {
            a = softSat(a * 1.75f);
            return softSat(a * (1.3f + tone * 0.4f));
        }
        if (mode == 2) {
            a = softSat(a * 2.4f);
            return softSat(a * (1.5f + tone * 0.5f));
        }
        a = softSat(a * 1.55f);
        float b = softSat(a * (1.25f + tone * 0.55f));
        b += 0.015f * a * a / (1.0f + a * a);
        return b;
    }

    float readBuf(const std::vector<float>& buf, float pos) const {
        while (pos < 0.0f) pos += kPitchBufSize;
        while (pos >= kPitchBufSize) pos -= kPitchBufSize;
        const int idx = static_cast<int>(pos);
        const float frac = pos - static_cast<float>(idx);
        const float s0 = buf[idx];
        const float s1 = buf[(idx + 1) % kPitchBufSize];
        return s0 + (s1 - s0) * frac;
    }

    void updateMeter(float& m, float target) const {
        m = (target > m) ? (target + (m - target) * meterAtt) : (target + (m - target) * meterRel);
    }

    double sr = 48000.0;
    float meterAtt = 0.99f, meterRel = 0.999f;
    std::vector<float> pBufL, pBufR, psBufL, psBufR;
    int pWrite = 0, psWrite = 0;
    float pPhase = 0.0f, psPhase = 0.0f, psEnv = 0.0f;
    float hpL = 0.0f, hpR = 0.0f, tightL = 0.0f, tightR = 0.0f;
    float wahEnv = 0.0f, wahLpL = 0.0f, wahBpL = 0.0f, wahHpL = 0.0f, wahLpR = 0.0f, wahBpR = 0.0f, wahHpR = 0.0f;
    float boostLowL = 0.0f, boostLowR = 0.0f, boostMidL = 0.0f, boostMidR = 0.0f, boostHighL = 0.0f, boostHighR = 0.0f;
    float bassL = 0.0f, bassR = 0.0f, midLowL = 0.0f, midLowR = 0.0f, midHighL = 0.0f, midHighR = 0.0f;
    float low180L = 0.0f, low180R = 0.0f, low450L = 0.0f, low450R = 0.0f;
    float biteLowL = 0.0f, biteLowR = 0.0f, biteHighL = 0.0f, biteHighR = 0.0f;
    float edgeLowL = 0.0f, edgeLowR = 0.0f, edgeHighL = 0.0f, edgeHighR = 0.0f;
    float airL = 0.0f, airR = 0.0f;
    float gateEnv = 0.0f, gateGain = 1.0f, compEnv = 0.0f, compGain = 1.0f, sagEnv = 0.0f, sagGain = 1.0f;
    mutable float tube1Meter = 0.0f, tube2Meter = 0.0f, tube3Meter = 0.0f, tube4Meter = 0.0f;
};