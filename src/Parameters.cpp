#include "Parameters.h"

using namespace juce;

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    enum Style { plain, percent, bipolarPercent, hertz, seconds, millis, degrees, octaves, decibels, times };
    auto add = [&layout] (const char* id, const char* name, float lo, float hi, float centre, float def, Style style)
    {
        NormalisableRange<float> range (lo, hi);
        if (centre != 0.5f * (lo + hi)) range.setSkewForCentre (centre);
        auto text = [style] (float v, int) -> String
        {
            switch (style)
            {
                case percent:        return String (roundToInt (v * 100)) + "%";
                case bipolarPercent: { const int n = roundToInt (v * 100); return (n > 0 ? "+" : "") + String (n) + "%"; }
                case hertz:          return String (v, v < 10 ? 1 : 0) + " Hz";
                case seconds:        return v < 1 ? String (roundToInt (v * 1000)) + " ms" : String (v, 1) + " s";
                case millis:         return String (roundToInt (v)) + " ms";
                case degrees:        return String (roundToInt (v)) + String::fromUTF8 ("\xc2\xb0");
                case octaves:        return String (v, 1) + " oct";
                case decibels:       return v <= -59.9f ? String ("-inf") : String (v, 1) + " dB";
                case times:          return "x" + String (v, 2);
                default:             return String (v, 2);
            }
        };
        auto parse = [style] (const String& t) -> float
        {
            const float v = t.retainCharacters ("-.0123456789").getFloatValue();
            if (style == percent || style == bipolarPercent) return v / 100.0f;
            if (style == seconds && t.containsIgnoreCase ("ms")) return v / 1000.0f;
            if (style == decibels && t.containsIgnoreCase ("inf")) return -60.0f;
            return v;
        };
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, def,
                    AudioParameterFloatAttributes().withStringFromValueFunction (text).withValueFromStringFunction (parse)));
    };
    auto choice = [&layout] (const char* id, const char* name, StringArray items, int def)
        { layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    auto integer = [&layout] (const char* id, const char* name, int lo, int hi, int def)
        { layout.add (std::make_unique<AudioParameterInt> (ParameterID { id, 1 }, name, lo, hi, def)); };
    auto toggle = [&layout] (const char* id, const char* name, bool def)
        { layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };

    choice  (pid::launchMode, "Launch Mode", { "Single", "Burst", "Stream", "Scatter" }, 0);
    integer (pid::burstCount, "Count", 2, 16, 6);
    add (pid::streamRate, "Rate", 0.5f, 120, 10, 8, hertz);
    add (pid::speed, "Speed", 0.2f, 20, 4, 4, plain);
    add (pid::angle, "Angle", 0, 360, 180, 30, degrees);
    add (pid::spread, "Spread", 0, 360, 180, 20, degrees);
    add (pid::mass, "Mass", 0.1f, 10, 1, 1, plain);
    add (pid::elasticity, "Bounce", 0, 1.1f, 0.55f, 0.9f, percent);
    add (pid::lifetime, "Life", 0.1f, 30, 4, 5, seconds);
    toggle (pid::gate, "Gate", false);
    toggle (pid::collide, "Collide", true);
    add (pid::emitX, "Emitter X", -0.9f, 0.9f, 0, 0, bipolarPercent);
    add (pid::emitY, "Emitter Y", -0.9f, 0.9f, 0, 0, bipolarPercent);
    add (pid::size, "Chamber", 0.05f, 1, 0.4f, 1, percent);

    add (pid::gravityX, "Gravity X", -1, 1, 0, 0, bipolarPercent);
    add (pid::gravityY, "Gravity Y", -1, 1, 0, 0.3f, bipolarPercent);
    choice (pid::fieldMode, "Field Mode", { "Off", "Attract", "Repel", "Orbit" }, 0);
    add (pid::fieldStrength, "Field", 0, 1, 0.5f, 0.4f, percent);
    add (pid::charge, "Charge", -1, 1, 0, 0, bipolarPercent);
    add (pid::chaosTilt, "Chaos Tilt", 0, 1, 0.5f, 0, percent);

    const StringArray materials { "Metal", "Glass", "Wood", "Membrane", "Crystal", "Void", "Sticky" };
    choice (pid::wallTop, "Top Wall", materials, 0);
    choice (pid::wallBottom, "Bottom Wall", materials, 0);
    choice (pid::wallLeft, "Left Wall", materials, 1);
    choice (pid::wallRight, "Right Wall", materials, 1);
    choice (pid::coreMaterial, "Particle Material", materials, 4);

    integer (pid::modeCount, "Modes", 4, 32, 16);
    add (pid::warp, "Warp", -1, 1, 0, 0, bipolarPercent);
    add (pid::strikePos, "Strike", 0, 1, 0.5f, 0.3f, percent);
    add (pid::decay, "Decay", 0.05f, 12, 1.5f, 1.5f, seconds);
    add (pid::brightness, "Bright", 0, 1, 0.5f, 0.6f, percent);

    add (pid::fmDepth, "FM Depth", 0, 1, 0.5f, 0.4f, percent);
    add (pid::fmRatio, "FM Ratio", 0.25f, 8, 2, 1.5f, times);
    add (pid::zapTime, "Zap Time", 5, 1000, 120, 80, millis);
    add (pid::zapDrop, "Zap Drop", 0, 6, 3, 3, octaves);
    add (pid::bodyZap, "Body / Zap", 0, 1, 0.5f, 0.25f, percent);

    add (pid::smearMix, "Smear", 0, 1, 0.5f, 0.25f, percent);
    add (pid::space, "Space", 0, 1, 0.5f, 0.4f, percent);
    add (pid::atmosphere, "Air", 0, 1, 0.5f, 0.6f, percent);
    add (pid::entropy, "Entropy", 0, 1, 0.5f, 0.2f, percent);
    choice (pid::chaosType, "Chaos Source", { "Lorenz", "Rossler", "Pendulum", "LFO" }, 0);
    add (pid::chaosRate, "Chaos Rate", 0.02f, 8, 0.8f, 0.5f, times);

    add (pid::drive, "Drive", 0, 1, 0.5f, 0, percent);
    add (pid::width, "Width", 0, 2, 1, 1, percent);
    add (pid::volume, "Volume", -60, 6, -12, -6, decibels);
    return layout;
}

ParamReader::ParamReader (AudioProcessorValueTreeState& s)
{
#define COLLIDER_BIND(name) name = s.getRawParameterValue (pid::name); jassert (name != nullptr);
    COLLIDER_BIND (launchMode) COLLIDER_BIND (burstCount) COLLIDER_BIND (streamRate) COLLIDER_BIND (speed) COLLIDER_BIND (angle)
    COLLIDER_BIND (spread) COLLIDER_BIND (mass) COLLIDER_BIND (elasticity) COLLIDER_BIND (lifetime) COLLIDER_BIND (gate)
    COLLIDER_BIND (collide) COLLIDER_BIND (emitX) COLLIDER_BIND (emitY) COLLIDER_BIND (size)
    COLLIDER_BIND (gravityX) COLLIDER_BIND (gravityY) COLLIDER_BIND (fieldMode) COLLIDER_BIND (fieldStrength)
    COLLIDER_BIND (charge) COLLIDER_BIND (chaosTilt)
    COLLIDER_BIND (wallTop) COLLIDER_BIND (wallBottom) COLLIDER_BIND (wallLeft) COLLIDER_BIND (wallRight) COLLIDER_BIND (coreMaterial)
    COLLIDER_BIND (modeCount) COLLIDER_BIND (warp) COLLIDER_BIND (strikePos) COLLIDER_BIND (decay) COLLIDER_BIND (brightness)
    COLLIDER_BIND (fmDepth) COLLIDER_BIND (fmRatio) COLLIDER_BIND (zapTime) COLLIDER_BIND (zapDrop) COLLIDER_BIND (bodyZap)
    COLLIDER_BIND (smearMix) COLLIDER_BIND (space) COLLIDER_BIND (atmosphere) COLLIDER_BIND (entropy) COLLIDER_BIND (chaosType)
    COLLIDER_BIND (chaosRate) COLLIDER_BIND (drive) COLLIDER_BIND (width) COLLIDER_BIND (volume)
#undef COLLIDER_BIND
}

collider::Params ParamReader::read() const
{
    auto f = [] (Ptr p) { return p->load (std::memory_order_relaxed); };
    auto i = [&f] (Ptr p) { return roundToInt (f (p)); };
    collider::Params p;
    p.launchMode = i (launchMode);  p.burstCount = i (burstCount);   p.streamRate = f (streamRate);
    p.speed = f (speed);            p.angle = f (angle);             p.spread = f (spread);
    p.mass = f (mass);              p.elasticity = f (elasticity);   p.lifetime = f (lifetime);
    p.gate = f (gate) > 0.5f;       p.collide = f (collide) > 0.5f;
    p.emitX = f (emitX);            p.emitY = f (emitY);             p.size = f (size);
    p.gravityX = f (gravityX);      p.gravityY = f (gravityY);
    p.fieldMode = i (fieldMode);    p.fieldStrength = f (fieldStrength);
    p.charge = f (charge);          p.chaosTilt = f (chaosTilt);
    p.material = { i (wallTop), i (wallBottom), i (wallLeft), i (wallRight), i (coreMaterial) };
    p.modes = i (modeCount);        p.warp = f (warp);               p.strikePos = f (strikePos);
    p.decay = f (decay);            p.brightness = f (brightness);
    p.fmDepth = f (fmDepth);        p.fmRatio = f (fmRatio);         p.zapTime = f (zapTime);
    p.zapDrop = f (zapDrop);        p.bodyZap = f (bodyZap);
    p.smearMix = f (smearMix);      p.space = f (space);             p.atmosphere = f (atmosphere);
    p.entropy = f (entropy);        p.chaosType = i (chaosType);     p.chaosRate = f (chaosRate);
    p.drive = f (drive);            p.width = f (width);             p.volumeDb = f (volume);
    return p;
}
