// xr_frame_probe.cpp — see xr_frame_probe.h.
//
// Pure half shared by both builds; live half only with
// LINKPOINT_OCULUS_HAVE_OPENXR (real loader, M19.2). All
// info/state structs are handed over through the local mirrors
// (the M19.11/M19.12 pattern), verified against the pinned
// 1.1.65 headers.
#include "linkpoint_oculus/xr_frame_probe.h"

#include <chrono>
#include <cstddef>
#include <thread>

#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)
#include <openxr/openxr.h>
#endif

namespace lpoculus {

std::string xr_session_state_name(int32_t state) {
    switch (state) {
        case kXrSessionStateUnknown: return "UNKNOWN";
        case kXrSessionStateIdle: return "IDLE";
        case kXrSessionStateReady: return "READY";
        case kXrSessionStateSynchronized: return "SYNCHRONIZED";
        case kXrSessionStateVisible: return "VISIBLE";
        case kXrSessionStateFocused: return "FOCUSED";
        case kXrSessionStateStopping: return "STOPPING";
        case kXrSessionStateLossPending: return "LOSS_PENDING";
        case kXrSessionStateExiting: return "EXITING";
        default:
            return "state " + std::to_string(state);
    }
}

FrameProbeAction frame_probe_action_for_state(int32_t state,
                                              bool session_begun) {
    switch (state) {
        case kXrSessionStateReady:
            return session_begun ? FrameProbeAction::kRunFrame
                                 : FrameProbeAction::kBeginSession;
        case kXrSessionStateSynchronized:
        case kXrSessionStateVisible:
        case kXrSessionStateFocused:
            // Only reachable once begun; if somehow observed
            // before, polling on is the honest move.
            return session_begun ? FrameProbeAction::kRunFrame
                                 : FrameProbeAction::kWaitForReady;
        case kXrSessionStateStopping:
            return FrameProbeAction::kEndSession;
        case kXrSessionStateLossPending:
        case kXrSessionStateExiting:
            return FrameProbeAction::kGiveUp;
        case kXrSessionStateUnknown:
        case kXrSessionStateIdle:
            return FrameProbeAction::kWaitForReady;
        default:
            return FrameProbeAction::kGiveUp;
    }
}

XrFrameInputs build_xr_frame_inputs(
    const ProbeResult& probe, bool session_present,
    uint32_t swapchains_created,
    const std::vector<uint32_t>& images_per_eye) {
    XrFrameInputs inputs;
    inputs.view_configuration_type =
        probe.selected_view_configuration;
    inputs.blend_mode = probe.selected_blend_mode;
    inputs.swapchain_count = swapchains_created;
    if (probe.selected_view_configuration !=
        kViewConfigPrimaryStereo)
        inputs.blockers.push_back(
            "primary-stereo view configuration not selected");
    if (probe.selected_blend_mode != kBlendModeOpaque)
        inputs.blockers.push_back(
            "opaque environment blend mode not selected");
    if (!session_present)
        inputs.blockers.push_back("no XrSession created");
    if (swapchains_created != 2)
        inputs.blockers.push_back(
            "expected 2 swapchains for the frame cycle, got " +
            std::to_string(swapchains_created));
    if (images_per_eye.size() < 2) {
        inputs.blockers.push_back(
            "swapchain image counts not reported for both eyes");
    } else {
        for (size_t eye = 0; eye < 2; ++eye)
            if (images_per_eye[eye] == 0)
                inputs.blockers.push_back(
                    "eye " + std::to_string(eye) +
                    " swapchain has no images");
    }
    return inputs;
}

std::vector<std::string> validate_frame_loop_target(
    uint32_t max_frames) {
    std::vector<std::string> problems;
    if (max_frames == 0)
        problems.push_back(
            "frame loop target is 0 frames — nothing to run");
    if (max_frames > kSustainedVrMaxFrames)
        problems.push_back(
            "frame loop target " + std::to_string(max_frames) +
            " exceeds the sustained-run cap of " +
            std::to_string(kSustainedVrMaxFrames) + " frames");
    return problems;
}

uint32_t frame_ready_max_event_polls(uint32_t max_frames) {
    return max_frames > kFrameProbeMaxFrames
               ? kSustainedReadyMaxEventPolls
               : kFrameProbeMaxEventPolls;
}

namespace {

// Every known long flag, shared by the M19.63 suggestion
// and the M19.67 abbreviation expansion.
const char* const kKnownVrRunFlags[] = {
    "--help",    "--version",   "--probe",
    "--vr",      "--vr-frames", "--vr-seconds",
    "--vr-minutes",
};

// M19.63: closest known long flag to an unknown argument,
// for a "did you mean" hint in the error. Edit distance
// (insert/delete/substitute) against the flag name only —
// an equals value is stripped first, so "--vr-frame=60"
// suggests "--vr-frames". Short names must be one edit
// away ("--xx" suggests nothing); longer names may be
// two. Empty when nothing is close: a guess further away
// than that would mislead more than it helps, and the
// probe fallback applies either way.
//
// M19.66: a case-mangled known flag ("--VR", "--Help",
// "--Vr-Frames=60", "-H", "-v") is checked first: flags
// are case-sensitive, so it stays an unknown argument,
// but the hint names the exact known spelling instead of
// measuring case flips as edits ("--VR" is two edits from
// "--vr", past the short-name limit, and got no hint).
// The suggestion still never honours the flag.
std::string vr_run_flag_suggestion(const std::string& arg) {
    const std::string name =
        arg.substr(0, arg.find('='));
    const auto& kKnown = kKnownVrRunFlags;
    const auto lowered = [](const std::string& s) {
        std::string out = s;
        for (char& c : out)
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c - 'A' + 'a');
        return out;
    };
    const std::string folded = lowered(name);
    for (const char* known_c : kKnown)
        if (folded == known_c)
            return known_c;
    if (folded == "-h")
        return "-h";
    if (folded == "-v")
        return "-V";
    std::string best;
    size_t best_distance = name.size() + 1;
    for (const char* known_c : kKnown) {
        const std::string known = known_c;
        std::vector<size_t> prev(known.size() + 1);
        std::vector<size_t> cur(known.size() + 1);
        for (size_t j = 0; j <= known.size(); ++j)
            prev[j] = j;
        for (size_t i = 1; i <= name.size(); ++i) {
            cur[0] = i;
            for (size_t j = 1; j <= known.size(); ++j) {
                const size_t substitute =
                    prev[j - 1] +
                    (name[i - 1] == known[j - 1] ? 0 : 1);
                const size_t erase = prev[j] + 1;
                const size_t insert = cur[j - 1] + 1;
                cur[j] = substitute < erase
                             ? (substitute < insert
                                    ? substitute
                                    : insert)
                             : (erase < insert ? erase
                                               : insert);
            }
            prev.swap(cur);
        }
        if (prev[known.size()] < best_distance) {
            best_distance = prev[known.size()];
            best = known;
        }
    }
    const size_t limit = best.size() <= 4 ? 1 : 2;
    return best_distance <= limit ? best : std::string();
}

}  // namespace

VrRunOptions parse_vr_run_args(
    const std::vector<std::string>& args) {
    VrRunOptions options;
    bool saw_vr = false;
    bool saw_frames = false;
    bool saw_help = false;
    bool saw_version = false;
    bool saw_probe = false;
    bool saw_seconds = false;
    bool saw_minutes = false;
    uint32_t explicit_frames = 0;
    double explicit_seconds = 0;
    double explicit_minutes = 0;
    uint32_t explicit_duration_frames = 0;
    const auto fail = [&options](const std::string& error) {
        // Probe fallback: a typo never silently long-runs.
        options.sustained = false;
        options.help = false;
        options.version = false;
        options.probe = false;
        options.vr = false;
        options.vr_frames = 0;
        options.vr_seconds = 0;
        options.vr_minutes = 0;
        options.frames = kVrRunProbeFrames;
        options.error = error;
        return options;
    };
    const auto unknown = [&fail](const std::string& arg) {
        const std::string suggestion =
            vr_run_flag_suggestion(arg);
        return fail("unknown argument '" + arg + "'" +
                    (suggestion.empty()
                         ? std::string()
                         : " (did you mean '" + suggestion +
                               "'?)") +
                    " (expected --help, --version, "
                    "--probe, --vr, --vr-frames N / "
                    "--vr-frames=N, --vr-seconds N / "
                    "--vr-seconds=N, --vr-minutes N / "
                    "--vr-minutes=N, or -- to end "
                    "options)");
    };
    // M19.72: the Windows slash form of a known flag
    // ("/vr", "/vr-frames=60", "/?" for help, "/h",
    // "/V", "/hV") is the same flag — this is a Windows
    // program, and a hardware-run invocation typed the
    // native way must not fall back to the probe run as
    // an unexpected positional. Only a name that is a
    // known flag, an unambiguous-or-ambiguous prefix of
    // one, or a case-mangling of one converts ("/VR"
    // becomes "--VR" and stays unknown with its
    // suggestion, never honoured); anything else
    // starting with '/' ("/tmp", "/bogus") is untouched
    // and keeps its positional error. Conversion
    // precedes abbreviation expansion and dispatch, so
    // duplicates, conflicts, precedence, and the
    // takes-no-value error all see the full spelling.
    const auto normalize_slash =
        [](const std::string& arg) -> std::string {
        if (arg.size() < 2 || arg[0] != '/')
            return arg;
        // M19.73: a colon separates the value the
        // Windows way ("/vr-frames:60") exactly like
        // "=" does; both become the equals form here.
        const size_t sep = arg.find_first_of("=:");
        const std::string name = arg.substr(1, sep - 1);
        const std::string rest =
            sep == std::string::npos
                ? std::string()
                : "=" + arg.substr(sep + 1);
        if (name.empty()) return arg;
        if (name == "?") return "--help" + rest;
        if (name == "h" || name == "V") {
            // A value on a short flag ("/h:x") names the
            // long flag so the takes-no-value error can
            // name it too, instead of an unknown cluster.
            if (!rest.empty())
                return (name == "h" ? "--help"
                                    : "--version") +
                       rest;
            return "-" + name;
        }
        if (name == "hV" || name == "Vh")
            return "-" + name + rest;
        // M19.75: underscores in the name are hyphens
        // ("/vr_frames=60"); see normalize_underscore.
        std::string candidate = name;
        for (char& c : candidate)
            if (c == '_') c = '-';
        std::string lowered = candidate;
        for (char& c : lowered)
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c - 'A' + 'a');
        for (const char* known_c : kKnownVrRunFlags) {
            const std::string known =
                std::string(known_c).substr(2);
            if (lowered == known ||
                (known.size() > lowered.size() &&
                 known.rfind(lowered, 0) == 0))
                return "--" + candidate + rest;
        }
        return arg;
    };
    // M19.74: the single-dash form of a long flag
    // ("-vr", "-help", "-vr-frames=60",
    // "-vr-frames:60") is the same flag — the other
    // spelling a hardware-run invocation typed from
    // habit (Java / Windows tools) must not fall back
    // to the probe run over. Only a name that is a
    // known flag, a prefix of one, or a case-mangling
    // of one converts ("-VR" becomes "--VR" and stays
    // unknown with its suggestion, never honoured);
    // anything else ("-bogus", "-tmp") is untouched
    // and keeps its unknown-cluster error, and the
    // short forms ("-h", "-V", "-hV") are unchanged.
    // Conversion precedes abbreviation expansion and
    // dispatch, so duplicates, conflicts, precedence,
    // the ambiguous prefix error, and the
    // takes-no-value error ("-vr:true", "-h:x") all
    // see the full spelling.
    const auto normalize_single_dash =
        [](const std::string& arg) -> std::string {
        if (arg.size() < 3 || arg[0] != '-' ||
            arg[1] == '-')
            return arg;
        const size_t sep = arg.find_first_of("=:");
        const std::string name = arg.substr(1, sep - 1);
        const std::string rest =
            sep == std::string::npos
                ? std::string()
                : "=" + arg.substr(sep + 1);
        if (name == "h" || name == "V") {
            if (!rest.empty())
                return (name == "h" ? "--help"
                                    : "--version") +
                       rest;
            return arg;
        }
        if (name == "hV" || name == "Vh") return arg;
        // M19.75: underscores in the name are hyphens
        // ("-vr_frames=60"); see normalize_underscore.
        std::string candidate = name;
        for (char& c : candidate)
            if (c == '_') c = '-';
        std::string lowered = candidate;
        for (char& c : lowered)
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c - 'A' + 'a');
        for (const char* known_c : kKnownVrRunFlags) {
            const std::string known =
                std::string(known_c).substr(2);
            if (lowered == known ||
                (known.size() > lowered.size() &&
                 known.rfind(lowered, 0) == 0))
                return "--" + candidate + rest;
        }
        return arg;
    };
    // M19.75: the underscore spelling of a long flag
    // ("--vr_frames=60", "--vr_seconds 2",
    // "--vr_minutes:1") is the same flag — the other
    // separator a hardware-run invocation typed from
    // habit (environment-variable / config spelling)
    // must not fall back to the probe run over. Only
    // a name that is a known flag with underscores
    // substituted for hyphens, a prefix of one, or a
    // case-mangling of one converts ("--VR_FRAMES"
    // becomes "--VR-FRAMES" and stays unknown with
    // its suggestion, never honoured); a word with
    // underscores that is no flag ("--bogus_name")
    // is untouched and keeps its unknown error. The
    // slash and single-dash normalizers above apply
    // the same substitution, so "/vr_frames" and
    // "-vr_frames" are the same flag too. Conversion
    // precedes the colon conversion, abbreviation
    // expansion, and dispatch, so duplicates across
    // forms, the ambiguous prefix error, and a
    // missing value before an underscore option all
    // see the full spelling. (No takes-no-value flag
    // has a hyphen, so none has an underscore form.)
    const auto normalize_underscore =
        [](const std::string& arg) -> std::string {
        if (arg.size() < 3 || arg.rfind("--", 0) != 0)
            return arg;
        const size_t sep = arg.find_first_of("=:");
        const std::string name = arg.substr(2, sep - 2);
        const std::string rest =
            sep == std::string::npos
                ? std::string()
                : arg.substr(sep);
        std::string candidate = name;
        for (char& c : candidate)
            if (c == '_') c = '-';
        if (candidate == name) return arg;
        std::string lowered = candidate;
        for (char& c : lowered)
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c - 'A' + 'a');
        for (const char* known_c : kKnownVrRunFlags) {
            const std::string known =
                std::string(known_c).substr(2);
            if (lowered == known ||
                (known.size() > lowered.size() &&
                 known.rfind(lowered, 0) == 0))
                return "--" + candidate + rest;
        }
        return arg;
    };
    // M19.68: a value flag followed by another option
    // ("--vr-frames --help") is a missing value, not a
    // non-numeric one: naming "--help" as a bad frame
    // count sends the reader hunting a typo in a flag
    // spelled right, and the option after it must not
    // be honoured either. A negative number ("-5") is
    // not option-like and keeps its not-a-count error.
    // A slash-form option ("/help", M19.72) counts too.
    const auto option_like =
        [&normalize_slash](const std::string& value) {
            return (value.size() >= 2 && value[0] == '-' &&
                    ((value[1] >= 'a' && value[1] <= 'z') ||
                     (value[1] >= 'A' && value[1] <= 'Z') ||
                     value[1] == '-')) ||
                   normalize_slash(value) != value;
        };
    // M19.76: a count may carry thousands separators
    // ("--vr-frames=54,000", "--vr-frames=54_000") —
    // the cap itself is a five-digit number a hardware
    // run types grouped, and it must not fall back to
    // the probe run as not-a-count. Grouping is strict:
    // one separator kind (comma or underscore, never
    // mixed), first group 1-3 digits, every later group
    // exactly 3 — a misgrouped value ("54,00", ",5400",
    // "5400,", "54,,000") stays not-a-count, never a
    // guess. Plain digits are unchanged. Accumulation
    // stops past the cap so a huge literal cannot
    // overflow; the caller names zero / over-cap.
    // M19.77: one leading '+' is the same count
    // ("--vr-frames=+60", "+54,000") — the explicit
    // positive sign scripts and typed invocations
    // carry. Only one, and only before a digit: "+"
    // alone, "++60", "+,5400", and any '-' stay
    // not-a-count; zero / over-cap keep their named
    // errors naming the value as typed.
    // M19.78: spaces/tabs padding a count are the same
    // count ("--vr-frames= 60 ", a quoted " 60" from a
    // script or copy-paste) — padding is trimmed before
    // the plus/grouping rules, so " +54,000 " works.
    // Interior whitespace ("6 0", "+ 60"), padding
    // around a separator ("54 ,000"), and a value that
    // is only padding stay not-a-count; zero / over-cap
    // keep their named errors naming the value as typed,
    // padding included.
    // M19.79: a count may carry its own unit as a suffix
    // ("--vr-frames=60f", "--vr-seconds=60s",
    // "--vr-minutes=1m", and the long forms "frames" /
    // "seconds" / "minutes", any case) — the way a
    // hardware-run invocation is typed when the unit is
    // spelled out. Only the flag's own unit converts:
    // a mismatched unit ("--vr-frames=60s",
    // "--vr-minutes=60s") is never converted and stays
    // not-a-count, as do a suffix alone and a doubled
    // suffix. The suffix is stripped after padding is
    // trimmed, and spaces/tabs between the count and
    // the suffix are trimmed with it, so
    // " +54,000 frames " works; zero / over-cap keep
    // their named errors naming the value as typed.
    // M19.80: a count may carry a decimal fraction
    // ("--vr-minutes=0.5", "--vr-seconds=1.5",
    // "--vr-frames=60.0") — half a minute is how a
    // short hardware run is typed, and it must not
    // fall back to the probe run. parse_count returns
    // thousandths of the flag's unit; the caller only
    // honours a fraction that lands on a whole frame
    // (60.5 frames, 0.01 seconds stay not-a-count,
    // never rounded). At most three fractional digits,
    // a digit on both sides of the point, no grouping
    // in the fraction; zero / over-cap keep their
    // named errors naming the value as typed.
    // M19.81: a count may carry a decimal exponent
    // ("--vr-frames=5.4e4", "--vr-seconds=1.5e1",
    // "--vr-minutes=15e-1") — the form scripts and
    // generated invocations emit for round counts.
    // The exponent only shifts the exact thousandths:
    // a result below one thousandth ("1e-4" minutes)
    // or off a whole frame stays not-a-count, never
    // rounded; "e" alone, "1e", "1e+", and a second
    // exponent stay not-a-count. A huge exponent is
    // the named over-cap / not-a-count error, never
    // an overflow; zero / over-cap keep their named
    // errors naming the value as typed.
    // M19.82: a count may be hexadecimal
    // ("--vr-frames=0xD2F0" is the cap,
    // "--vr-seconds=0x3c", "--vr-minutes=0x1") — the
    // form generated invocations and config snippets
    // emit. Hex digits consume a trailing "f" (it is
    // a digit, not the frames unit; "0x3c f" with a
    // space, or the long unit, still works), and no
    // fraction/exponent follows a hex count.
    // Underscores may separate hex digits, never lead,
    // trail, or double; "0x" alone, a non-hex letter,
    // and a second "x" stay not-a-count. A huge hex
    // count saturates to the named over-cap error,
    // never an overflow; zero keeps its named error
    // naming the value as typed.
    // M19.83: a count may be binary
    // ("--vr-frames=0b1101001011110000" is the cap,
    // "--vr-seconds=0b111100", "--vr-minutes=0b1") —
    // the other prefixed form generated invocations
    // emit, beside hexadecimal. No fraction/exponent
    // follows a binary count. Underscores may separate
    // binary digits, never lead, trail, or double;
    // "0b" alone, a digit past 1, and a second "b"
    // stay not-a-count. A huge binary count saturates
    // to the named over-cap error, never an overflow;
    // zero keeps its named error naming the value as
    // typed.
    // M19.84: a count may be octal
    // ("--vr-frames=0o151360" is the cap,
    // "--vr-seconds=0o74", "--vr-minutes=0o1") — the
    // remaining prefixed form generated invocations
    // emit, beside hexadecimal and binary. A leading
    // zero alone stays decimal ("074" is 74), never
    // silently octal. No fraction/exponent follows an
    // octal count. Underscores may separate octal
    // digits, never lead, trail, or double; "0o"
    // alone, a digit past 7, and a second "o" stay
    // not-a-count. A huge octal count saturates to
    // the named over-cap error, never an overflow;
    // zero keeps its named error naming the value as
    // typed.
    // M19.85: a count may carry the explicit decimal
    // prefix ("--vr-frames=0d54000" is the cap,
    // "--vr-seconds=0d60", "--vr-minutes=0d1") — the
    // form that names its radix beside hexadecimal,
    // binary, and octal, so a generated invocation
    // never has to guess whether a leading zero meant
    // octal. It follows the other prefixed forms: no
    // fraction/exponent or comma grouping follows it
    // (plain digits keep those), underscores may
    // separate decimal digits, never lead, trail, or
    // double; "0d" alone, a letter, and a second "d"
    // stay not-a-count. A huge decimal count
    // saturates to the named over-cap error, never
    // an overflow; zero keeps its named error naming
    // the value as typed.
    // M19.86: a count may be a ratio of two plain
    // decimal integers ("--vr-minutes=1/2",
    // "--vr-seconds=3/2", "--vr-frames=120/2") — the
    // form a hardware-run invocation is typed in when
    // half a minute is meant exactly, beside the
    // decimal fraction. Only a ratio exact to a
    // thousandth of the unit converts ("1/3" of a
    // minute stays not-a-count, never rounded, as a
    // sub-thousandth exponent does); a zero
    // denominator, a missing side, a second slash,
    // interior whitespace, and any non-digit side
    // stay not-a-count. The division is done on the
    // digit strings, so a huge ratio saturates to
    // the named over-cap error, never an overflow;
    // a zero numerator keeps its named zero error
    // naming the value as typed.
    // M19.87: a count may be a percentage of the
    // flag's cap ("--vr-frames=50%" is half the
    // sustained cap, "--vr-seconds=10%" is 60
    // seconds, "--vr-minutes=10%" is 1 minute) —
    // the form a hardware-run script asks for a
    // fraction of the longest run without knowing
    // the cap arithmetic. The percentage is a plain
    // decimal (grouping and a fraction of at most
    // three digits, like a plain count; no ratio,
    // radix, or exponent before the "%"), and only
    // a percentage landing exact to a thousandth of
    // the unit converts ("0.001%" of a minute stays
    // not-a-count, never rounded); "%" alone, a
    // second "%", interior whitespace, and a
    // trailing point stay not-a-count. Past 100% is
    // the named over-cap error, never an overflow,
    // however large the literal; "0%" keeps its
    // named zero error naming the value as typed.
    // M19.88: a duration count may be clock form
    // ("--vr-seconds=1:30" is 90 seconds,
    // "--vr-minutes=1:30" is 1.5 minutes, "10:00" is
    // either cap) — the form a hardware-run script
    // types a run length in off a stopwatch. Minutes
    // and exactly two second digits (00-59), with an
    // optional fraction of at most three digits after
    // the seconds; only the duration flags convert —
    // a colon count on "--vr-frames" stays
    // not-a-count, never guessed as time. Only a
    // clock exact to a thousandth of the unit
    // converts ("0:01" of a minute stays not-a-count,
    // never rounded, as a 1/60 ratio does); a second
    // colon, one or three second digits, seconds
    // past 59, a missing side, interior whitespace,
    // and a trailing point stay not-a-count. Past
    // the cap is the named over-cap error, never an
    // overflow, however large the minute side;
    // "0:00" keeps its named zero error naming the
    // value as typed.
    // M19.89: a duration count may be an ISO 8601
    // duration ("--vr-seconds=PT1M30S" is 90 seconds,
    // "--vr-minutes=PT1M30S" is 1.5 minutes, "PT10M"
    // is either cap) — the form generated invocations
    // and other tooling emit a run length in, beside
    // the clock form. Time part only ("PT..."), hours
    // then minutes then seconds, each at most once and
    // in that order, case-insensitive, with an
    // optional fraction (point or comma, at most
    // three digits) on the last component only; only
    // the duration flags convert — an ISO duration on
    // "--vr-frames" stays not-a-count. Only a duration
    // exact to a thousandth of the unit converts
    // ("PT1S" of a minute stays not-a-count, never
    // rounded); a date part ("P1D"), "PT" alone, a
    // repeated or out-of-order component, a missing
    // designator, interior whitespace, and a trailing
    // point stay not-a-count. Past the cap is the
    // named over-cap error, never an overflow,
    // however large a component; "PT0S" keeps its
    // named zero error naming the value as typed.
    // M19.90: a duration count may be compound units
    // ("--vr-seconds=1m30s" is 90 seconds,
    // "--vr-minutes=1m30s" is 1.5 minutes, "10m" is
    // either cap, "--vr-seconds=2m" is 120 seconds) —
    // the form a run length is typed in by hand,
    // beside the ISO form. Hours then minutes then
    // seconds, each at most once and in that order,
    // case-insensitive, long unit words too
    // (h/hr/hrs/hour/hours, m/min/mins/minute/
    // minutes, s/sec/secs/second/seconds), with an
    // optional fraction (point, at most three
    // digits) on the last component only; only the
    // duration flags convert — a compound duration
    // on "--vr-frames" stays not-a-count. A lone
    // own-unit suffix keeps the M19.79 parse, and a
    // lone seconds suffix on "--vr-minutes" stays
    // its mismatched suffix ("60s" there is still
    // not-a-count; "0m30s" is the compound half
    // minute). Only a duration exact to a thousandth
    // of the unit converts ("0m1s" of a minute stays
    // not-a-count, never rounded); a repeated or
    // out-of-order component, a missing unit or
    // number, a fraction before the last component,
    // interior whitespace, and a trailing point stay
    // not-a-count. Past the cap is the named
    // over-cap error, never an overflow, however
    // large a component ("999999h"); "0m0s" keeps
    // its named zero error naming the value as
    // typed.
    // M19.91: a compound duration may end in
    // milliseconds ("--vr-seconds=500ms" is half a
    // second, "--vr-seconds=1m30s500ms" is 90.5
    // seconds, "--vr-minutes=30000ms" is half a
    // minute) — the sub-second tail a hardware-run
    // script types for a short run, beside the
    // decimal fraction. Milliseconds come after
    // seconds, at most once, case-insensitive, long
    // unit words too (ms/msec/msecs/millisecond/
    // milliseconds); only the duration flags
    // convert — milliseconds on "--vr-frames" stay
    // not-a-count. Only a duration exact to a
    // thousandth of the unit converts: a fraction
    // of a millisecond ("1.5ms"), "500ms" of a
    // minute, and a millisecond count landing off
    // a whole frame ("10ms") stay not-a-count,
    // never rounded. Past the cap is the named
    // over-cap error, never an overflow, however
    // large the component; "0ms" keeps its named
    // zero error naming the value as typed.
    // M19.92: a compound duration may end in
    // microseconds ("--vr-seconds=500000us" is half
    // a second, "--vr-seconds=1s500000us" is 1.5
    // seconds, "--vr-minutes=30000000us" is half a
    // minute) — the sub-second tail generated
    // timing tooling emits, beside milliseconds.
    // Microseconds come after milliseconds, at most
    // once, case-insensitive, long unit words too
    // (us/usec/usecs/microsecond/microseconds);
    // only the duration flags convert —
    // microseconds on "--vr-frames" stay
    // not-a-count. Only a duration exact to a
    // thousandth of the unit converts: a fraction
    // of a microsecond ("1.5us"), a microsecond
    // count not a whole millisecond ("1500us"),
    // "500000us" of a minute, and a count landing
    // off a whole frame ("10000us") stay
    // not-a-count, never rounded. Past the cap is
    // the named over-cap error, never an overflow,
    // however large the component; "0us" keeps its
    // named zero error naming the value as typed.
    // M19.93: a compound duration may end in
    // nanoseconds ("--vr-seconds=500000000ns" is
    // half a second, "--vr-seconds=1s500000000ns"
    // is 1.5 seconds, "--vr-minutes=30000000000ns"
    // is half a minute) — the finest tail generated
    // timing tooling emits, beside microseconds.
    // Nanoseconds come after microseconds, at most
    // once, case-insensitive, long unit words too
    // (ns/nsec/nsecs/nanosecond/nanoseconds); only
    // the duration flags convert — nanoseconds on
    // "--vr-frames" stay not-a-count. Only a
    // duration exact to a thousandth of the unit
    // converts: a fraction of a nanosecond
    // ("1.5ns"), a nanosecond count not a whole
    // millisecond ("1500000ns"), "500000000ns" of a
    // minute, and a count landing off a whole frame
    // ("10000000ns") stay not-a-count, never
    // rounded. Past the cap is the named over-cap
    // error, never an overflow, however large the
    // component; "0ns" keeps its named zero error
    // naming the value as typed.
    // M19.94: a compound duration may end in
    // picoseconds ("--vr-seconds=500000000000ps" is
    // half a second,
    // "--vr-seconds=1s500000000000ps" is 1.5
    // seconds, "--vr-minutes=30000000000000ps" is
    // half a minute) — the finest tail generated
    // timing tooling emits, beside nanoseconds.
    // Picoseconds come after nanoseconds, at most
    // once, case-insensitive, long unit words too
    // (ps/psec/psecs/picosecond/picoseconds); only
    // the duration flags convert — picoseconds on
    // "--vr-frames" stay not-a-count. Only a
    // duration exact to a thousandth of the unit
    // converts: a fraction of a picosecond
    // ("1.5ps"), a picosecond count not a whole
    // millisecond ("1500000000ps"),
    // "500000000000ps" of a minute, and a count
    // landing off a whole frame ("10000000000ps")
    // stay not-a-count, never rounded. Past the cap
    // is the named over-cap error, never an
    // overflow, however large the component; "0ps"
    // keeps its named zero error naming the value
    // as typed.
    // M19.95: a compound duration may end in
    // femtoseconds ("--vr-seconds=500000000000000fs"
    // is half a second,
    // "--vr-seconds=1s500000000000000fs" is 1.5
    // seconds, "--vr-minutes=30000000000000000fs"
    // is half a minute) — the finest tail generated
    // timing tooling emits, beside picoseconds.
    // Femtoseconds come after picoseconds, at most
    // once, case-insensitive, long unit words too
    // (fs/fsec/fsecs/femtosecond/femtoseconds);
    // only the duration flags convert —
    // femtoseconds on "--vr-frames" stay
    // not-a-count. Only a duration exact to a
    // thousandth of the unit converts: a fraction
    // of a femtosecond ("1.5fs"), a femtosecond
    // count not a whole millisecond
    // ("1500000000000fs"),
    // "500000000000000fs" of a minute, and a count
    // landing off a whole frame
    // ("10000000000000fs") stay not-a-count, never
    // rounded. Past the cap is the named over-cap
    // error, never an overflow, however large the
    // component; "0fs" keeps its named zero error
    // naming the value as typed.
    // M19.96: a compound duration may end in
    // attoseconds ("--vr-seconds=500000000000000000as"
    // is half a second,
    // "--vr-seconds=1s500000000000000000as" is 1.5
    // seconds, "--vr-minutes=30000000000000000000as"
    // is half a minute) — the finest tail generated
    // timing tooling emits, beside femtoseconds.
    // Attoseconds come after femtoseconds, at most
    // once, case-insensitive, long unit words too
    // (as/asec/asecs/attosecond/attoseconds); only
    // the duration flags convert — attoseconds on
    // "--vr-frames" stay not-a-count. Only a
    // duration exact to a thousandth of the unit
    // converts: a fraction of an attosecond
    // ("1.5as"), an attosecond count not a whole
    // millisecond ("1500000000000as"),
    // "500000000000000000as" of a minute, and a count
    // landing off a whole frame
    // ("10000000000000000as") stay not-a-count, never
    // rounded. The cap count itself
    // (600000000000000000000as) overflows uint64_t,
    // so this component converts from its digit
    // string: exactness is the last fifteen digits
    // all zero, the millisecond quotient is the
    // digits before them, saturated past the cap.
    // Past the cap is the named over-cap error,
    // never an overflow, however large the
    // component; "0as" keeps its named zero error
    // naming the value as typed.
    // M19.97: a compound duration may end in
    // zeptoseconds ("--vr-seconds=500000000000000000000zs"
    // is half a second,
    // "--vr-seconds=1s500000000000000000000zs" is 1.5
    // seconds, "--vr-minutes=30000000000000000000000zs"
    // is half a minute) — the finest tail generated
    // timing tooling emits, beside attoseconds.
    // Zeptoseconds come after attoseconds, at most
    // once, case-insensitive, long unit words too
    // (zs/zsec/zsecs/zeptosecond/zeptoseconds); only
    // the duration flags convert — zeptoseconds on
    // "--vr-frames" stay not-a-count. Only a
    // duration exact to a thousandth of the unit
    // converts: a fraction of a zeptosecond
    // ("1.5zs"), a zeptosecond count not a whole
    // millisecond ("1500000000000000000zs"),
    // "500000000000000000000zs" of a minute, and a
    // count landing off a whole frame
    // ("10000000000000000000zs") stay not-a-count,
    // never rounded. The cap count itself
    // (600000000000000000000000zs) overflows
    // uint64_t, so this component converts from
    // its digit string: exactness is the last
    // eighteen digits all zero, the millisecond
    // quotient is the digits before them,
    // saturated past the cap. Past the cap is the
    // named over-cap error, never an overflow,
    // however large the component; "0zs" keeps
    // its named zero error naming the value as
    // typed.
    // M19.98: a compound duration may end in
    // yoctoseconds ("--vr-seconds=500000000000000000000000ys"
    // is half a second,
    // "--vr-seconds=1s500000000000000000000000ys" is 1.5
    // seconds, "--vr-minutes=30000000000000000000000000ys"
    // is half a minute) — the finest tail generated
    // timing tooling emits, beside zeptoseconds.
    // Yoctoseconds come after zeptoseconds, at most
    // once, case-insensitive, long unit words too
    // (ys/ysec/ysecs/yoctosecond/yoctoseconds); only
    // the duration flags convert — yoctoseconds on
    // "--vr-frames" stay not-a-count. Only a
    // duration exact to a thousandth of the unit
    // converts: a fraction of a yoctosecond
    // ("1.5ys"), a yoctosecond count not a whole
    // millisecond ("1500000000000000000000ys"),
    // "500000000000000000000000ys" of a minute, and a
    // count landing off a whole frame
    // ("10000000000000000000000ys") stay not-a-count,
    // never rounded. The cap count itself
    // (600000000000000000000000000ys) overflows
    // uint64_t, so this component converts from
    // its digit string: exactness is the last
    // twenty-one digits all zero, the millisecond
    // quotient is the digits before them,
    // saturated past the cap. Past the cap is the
    // named over-cap error, never an overflow,
    // however large the component; "0ys" keeps
    // its named zero error naming the value as
    // typed.
    // M19.99: a compound duration may end in
    // rontoseconds ("--vr-seconds=500000000000000000000000000rs"
    // is half a second,
    // "--vr-seconds=1s500000000000000000000000000rs" is 1.5
    // seconds, "--vr-minutes=30000000000000000000000000000rs"
    // is half a minute) — the finest tail generated
    // timing tooling emits, beside yoctoseconds.
    // Rontoseconds come after yoctoseconds, at most
    // once, case-insensitive, long unit words too
    // (rs/rsec/rsecs/rontosecond/rontoseconds); only
    // the duration flags convert — rontoseconds on
    // "--vr-frames" stay not-a-count. Only a
    // duration exact to a thousandth of the unit
    // converts: a fraction of a rontosecond
    // ("1.5rs"), a rontosecond count not a whole
    // millisecond ("1500000000000000000000000rs"),
    // "500000000000000000000000000rs" of a minute, and a
    // count landing off a whole frame
    // ("10000000000000000000000000rs") stay not-a-count,
    // never rounded. The cap count itself
    // (600000000000000000000000000000rs) overflows
    // uint64_t, so this component converts from
    // its digit string: exactness is the last
    // twenty-four digits all zero, the millisecond
    // quotient is the digits before them,
    // saturated past the cap. Past the cap is the
    // named over-cap error, never an overflow,
    // however large the component; "0rs" keeps
    // its named zero error naming the value as
    // typed.
    // M19.100: a compound duration may end in
    // quectoseconds ("--vr-seconds=500000000000000000000000000000qs"
    // is half a second,
    // "--vr-seconds=1s500000000000000000000000000000qs" is 1.5
    // seconds, "--vr-minutes=30000000000000000000000000000000qs" is
    // half a minute) — the finest tail generated
    // timing tooling emits, beside rontoseconds.
    // Quectoseconds come after rontoseconds, at most
    // once, case-insensitive, long unit words too
    // (qs/qsec/qsecs/quectosecond/quectoseconds); only
    // the duration flags convert — quectoseconds on
    // "--vr-frames" stay not-a-count. Only a
    // duration exact to a thousandth of the unit
    // converts: a fraction of a quectosecond
    // ("1.5qs"), a quectosecond count not a whole
    // millisecond ("1500000000000000000000000000qs"),
    // "500000000000000000000000000000qs" of a minute, and a
    // count landing off a whole frame
    // ("10000000000000000000000000000qs") stay not-a-count,
    // never rounded. The cap count itself
    // (600000000000000000000000000000000qs) overflows
    // uint64_t, so this component converts from
    // its digit string: exactness is the last
    // twenty-seven digits all zero, the millisecond
    // quotient is the digits before them,
    // saturated past the cap. Past the cap is the
    // named over-cap error, never an overflow,
    // however large the component; "0qs" keeps
    // its named zero error naming the value as
    // typed.
    // M19.101: a compound duration may carry
    // deciseconds ("--vr-seconds=5ds" is half a
    // second, "--vr-seconds=1s5ds" is 1.5
    // seconds, "--vr-minutes=300ds" is half a
    // minute) — the SI step between seconds and
    // milliseconds the compound form skipped.
    // Deciseconds come after seconds and before
    // milliseconds, at most once,
    // case-insensitive, long unit words too
    // (ds/dsec/dsecs/decisecond/deciseconds);
    // only the duration flags convert —
    // deciseconds on "--vr-frames" stay
    // not-a-count. Only a duration exact to a
    // thousandth of the unit converts: a
    // decisecond fraction below a whole
    // millisecond ("1.001ds"), "5ds" of a
    // minute, and a count landing off a whole
    // frame ("0.1ds") stay not-a-count, never
    // rounded. Past the cap is the named
    // over-cap error, never an overflow,
    // however large the component; "0ds" keeps
    // its named zero error naming the value as
    // typed.
    // M19.102: a compound duration may carry
    // centiseconds ("--vr-seconds=50cs" is half a
    // second, "--vr-seconds=1s50cs" is 1.5
    // seconds, "--vr-minutes=3000cs" is half a
    // minute) — the SI step between deciseconds
    // and milliseconds the compound form skipped.
    // Centiseconds come after deciseconds and
    // before milliseconds, at most once,
    // case-insensitive, long unit words too
    // (cs/csec/csecs/centisecond/centiseconds);
    // only the duration flags convert —
    // centiseconds on "--vr-frames" stay
    // not-a-count. Only a duration exact to a
    // thousandth of the unit converts: a
    // centisecond fraction below a whole
    // millisecond ("1.001cs"), "50cs" of a
    // minute, and a count landing off a whole
    // frame ("0.1cs") stay not-a-count, never
    // rounded. Past the cap is the named
    // over-cap error, never an overflow,
    // however large the component; "0cs" keeps
    // its named zero error naming the value as
    // typed.
    // M19.103: a compound duration may carry days
    // ("--vr-seconds=0.001d" is 86.4 seconds,
    // "--vr-seconds=0d1m30s" is 90 seconds,
    // "--vr-minutes=0.005d" is 7.2 minutes) — the
    // step above hours the compound form skipped.
    // Days come before hours (finer orders
    // renumbered behind it), at most once,
    // case-insensitive, long unit words too
    // (d/day/days); only the duration flags
    // convert — days on "--vr-frames" stay
    // not-a-count. A day fraction is exact to a
    // thousandth (86.4 s), so it converts; a
    // fraction before a finer component, repeated
    // or out-of-order components, and interior
    // whitespace stay not-a-count, never rounded.
    // The explicit-decimal prefix keeps its parse:
    // "0d60" is still decimal 60 (a bare number
    // after the day unit is not compound-shaped),
    // while "0d" alone is now the named zero
    // error. Past the cap is the named over-cap
    // error, never an overflow, however large the
    // component ("999999d", "1d"); "0d" keeps its
    // named zero error naming the value as typed.
    // M19.104: a compound duration may carry weeks
    // ("--vr-seconds=0w1m30s" is 90 seconds,
    // "--vr-minutes=0w0d1m30s" is 1.5 minutes) —
    // the step above days the compound form
    // skipped. Weeks come before days (finer
    // orders renumbered behind it), at most once,
    // case-insensitive, long unit words too
    // (w/week/weeks); only the duration flags
    // convert — weeks on "--vr-frames" stay
    // not-a-count. The smallest nonzero week
    // fraction exact to a thousandth ("0.001w",
    // 604.8 s) is already past either cap, so it
    // is the named over-cap error, never rounded
    // down; a fraction before a finer component,
    // repeated or out-of-order components, and
    // interior whitespace stay not-a-count. Past
    // the cap is the named over-cap error, never
    // an overflow, however large the component
    // ("999999w", "1w"); "0w" keeps its named
    // zero error naming the value as typed.
    // M19.105: a compound duration may carry
    // fortnights ("--vr-seconds=0fn1m30s" is 90
    // seconds, "--vr-minutes=0fn0w0d1m30s" is 1.5
    // minutes) — the exact 14-day step above weeks
    // (a month/year has no fixed length, so neither
    // is guessed). Fortnights come before weeks
    // (finer orders renumbered behind it), at most
    // once, case-insensitive, long unit words too
    // (fn/fortnight/fortnights); only the duration
    // flags convert — fortnights on "--vr-frames"
    // stay not-a-count. The smallest nonzero
    // fortnight fraction exact to a thousandth
    // ("0.001fn", 1209.6 s) is already past either
    // cap, so it is the named over-cap error, never
    // rounded down; a fraction before a finer
    // component, repeated or out-of-order
    // components, and interior whitespace stay
    // not-a-count. Past the cap is the named
    // over-cap error, never an overflow, however
    // large the component ("999999fn", "1fn");
    // "0fn" keeps its named zero error naming the
    // value as typed.
    // M19.106: an ISO 8601 duration may carry a
    // date part ("--vr-seconds=P0DT1M30S" is 90
    // seconds, "--vr-minutes=P0W0DT1M30S" is 1.5
    // minutes) — weeks then days before the "T",
    // fixed lengths only (week 7 days, day 24 h);
    // years and months have no fixed length, so
    // neither is guessed ("P1Y", date-part "P1M"
    // stay not-a-count; "M" after "T" is minutes
    // as before). Each component at most once, in
    // order, case-insensitive, fraction (point or
    // comma, at most three digits) on the last
    // component only; only the duration flags
    // convert — a date part on "--vr-frames" stays
    // not-a-count. "P0.001D" is 86.4 seconds and
    // converts; the smallest nonzero week fraction
    // ("P0.001W", 604.8 s) is already past either
    // cap, so it is the named over-cap error, never
    // rounded down. A fraction before a finer
    // component, "T" with no time components
    // ("P0DT"), "P" alone, a repeated or
    // out-of-order component, a missing designator
    // or number, interior whitespace, and a
    // trailing point stay not-a-count. Past the cap
    // is the named over-cap error, never an
    // overflow, however large a component
    // ("P999999W", "P1D", "P1W"); "P0W" keeps its
    // named zero error naming the value as typed.
    // M19.107: a clock duration may carry hours
    // ("--vr-seconds=0:01:30" is 90 seconds,
    // "--vr-minutes=0:01:30" is 1.5 minutes,
    // "0:10:00" is either cap) — the H:MM:SS form a
    // stopwatch / generated script emits beside the
    // M:SS form. Hours any digits, then exactly two
    // minute digits and two second digits, each
    // 00-59, optional fraction (<=3 digits) after
    // the seconds; only duration flags convert.
    // Only exact-to-a-thousandth converts
    // ("0:00:01" of a minute stays not-a-count);
    // a third colon, one/three minute or second
    // digits, minutes/seconds past 59, a missing
    // side, interior whitespace, trailing point
    // stay not-a-count. Past cap named over-cap,
    // never overflow ("999999:00:00", "1:00:00");
    // "0:00:00" keeps named zero error.
    // M19.108: a clock duration may carry days
    // ("--vr-seconds=0:00:01:30" is 90 seconds,
    // "--vr-minutes=0:00:01:30" is 1.5 minutes,
    // "0:00:10:00" is either cap) — the D:HH:MM:SS
    // form generated scripts emit beside H:MM:SS.
    // Days any digits, then exactly two hour digits
    // 00-23, two minute and two second digits each
    // 00-59, optional fraction (<=3 digits) after
    // the seconds; only duration flags convert.
    // Only exact-to-a-thousandth converts
    // ("0:00:00:01" of a minute stays not-a-count);
    // a fourth colon, one/three hour/minute/second
    // digits, hours past 23, minutes/seconds past
    // 59, a missing side, interior whitespace,
    // trailing point stay not-a-count. Past cap
    // named over-cap, never overflow
    // ("999999:00:00:00", "1:00:00:00");
    // "0:00:00:00" keeps named zero error. The
    // M19.107 check that pinned "0:01:30:00" as a
    // third colon now pins a fourth colon there:
    // that value is a days clock past the cap.
    // M19.109: a clock duration may carry weeks
    // ("--vr-seconds=0:00:00:01:30" is 90 seconds,
    // "--vr-minutes=0:00:00:01:30" is 1.5 minutes,
    // "0:00:00:10:00" is either cap) — the
    // W:DD:HH:MM:SS form generated scripts emit
    // beside D:HH:MM:SS. Weeks any digits, then
    // exactly two day digits 00-06, two hour
    // digits 00-23, two minute and two second
    // digits each 00-59, optional fraction (<=3
    // digits) after the seconds; only duration
    // flags convert. Only exact-to-a-thousandth
    // converts ("0:00:00:00:01" of a minute stays
    // not-a-count); a fifth colon, one/three
    // day/hour/minute/second digits, days past 6,
    // hours past 23, minutes/seconds past 59, a
    // missing side, interior whitespace, trailing
    // point stay not-a-count. Past cap named
    // over-cap, never overflow
    // ("999999:00:00:00:00", "1:00:00:00:00");
    // "0:00:00:00:00" keeps named zero error. The
    // M19.108 checks that pinned "0:00:01:30:00"
    // as a fourth colon now pin a fifth colon
    // there: that value is a weeks clock past cap.
    // M19.110: a clock duration may carry
    // fortnights ("--vr-seconds=0:00:00:00:01:30"
    // is 90 seconds, "--vr-minutes=0:00:00:00:01:30"
    // is 1.5 minutes, "0:00:00:00:10:00" is either
    // cap) — the F:WW:DD:HH:MM:SS form generated
    // scripts emit beside W:DD:HH:MM:SS, exactly
    // 14 days (month/year not guessed). Fortnights
    // any digits, then exactly two week digits
    // 00-01, two day digits 00-06, two hour digits
    // 00-23, two minute and two second digits each
    // 00-59, optional fraction (<=3 digits) after
    // the seconds; only duration flags convert.
    // Only exact-to-a-thousandth converts
    // ("0:00:00:00:00:01" of a minute stays
    // not-a-count); a sixth colon, one/three
    // week/day/hour/minute/second digits, weeks
    // past 1, days past 6, hours past 23,
    // minutes/seconds past 59, a missing side,
    // interior whitespace, trailing point stay
    // not-a-count. Past cap named over-cap, never
    // overflow ("999999:00:00:00:00:00",
    // "1:00:00:00:00:00"); "0:00:00:00:00:00"
    // keeps named zero error. The M19.109 checks
    // that pinned "0:00:00:01:30:00" as a fifth
    // colon now pin a sixth colon there: that
    // value is a fortnights clock past cap.
    // M19.111: a compound duration may separate
    // its components with spaces/tabs
    // ("--vr-seconds=1m 30s" is 90 seconds,
    // "--vr-minutes=1m 30s" is 1.5 minutes,
    // "10m 0s" is either cap) — the systemd-style
    // form generated scripts emit beside the
    // joined form. One or more spaces/tabs
    // between components only: after a unit,
    // before the next component's digits; never
    // between a number and its unit ("1 m30s",
    // "1m 30 s" stay not-a-count), and a
    // separator with no following component is
    // not an empty component. All compound rules
    // stand (order, at most once, fraction on
    // the last component only, exact to a
    // thousandth); only duration flags convert —
    // a spaced compound on "--vr-frames" stays
    // not-a-count. Past cap named over-cap,
    // never overflow ("999999h 0m"); "0m 0s"
    // keeps named zero error naming the value
    // as typed. The earlier checks that pinned
    // spaced compounds as malformed now pin a
    // space inside a component there.
    // M19.112: spaces/tabs may also sit between a
    // compound component's number and its unit
    // ("--vr-seconds=1 minute 30 seconds" is 90
    // seconds, "--vr-minutes=1 m 30 s" is 1.5
    // minutes, "10 m 0 s" is either cap) — the
    // fully spaced human form beside the joined
    // and component-spaced forms; a lone own-unit
    // suffix already allowed the space (M19.79).
    // One or more spaces/tabs after the number
    // (fraction included, "1.5 m" on the last
    // component) and before the unit word only:
    // never inside the digits or before the
    // fraction point ("1 0m30s", "1 .5m" stay
    // not-a-count), and a separator with no unit
    // after it ("1m 30", "1 30s") is not an empty
    // unit. All compound rules stand (order, at
    // most once, fraction on the last component
    // only, exact to a thousandth); only duration
    // flags convert — a fully spaced compound on
    // "--vr-frames" stays not-a-count. Past cap
    // named over-cap, never overflow
    // ("999999 h 0 m"); "0 m 0 s" keeps named zero
    // error naming the value as typed. The
    // earlier checks that pinned a space before a
    // unit as malformed now pin a space inside
    // the digits there.
    // M19.113: compound components may be joined
    // by the conjunction "and"
    // ("--vr-seconds=1 minute and 30 seconds" is
    // 90 seconds, "--vr-minutes=1m and 30s" is
    // 1.5 minutes, "10m and 0s" is either cap) —
    // the human list form beside the spaced
    // forms. The conjunction sits between
    // components only, case-insensitive, with one
    // or more spaces/tabs on each side and a
    // component after it: a leading, trailing, or
    // doubled "and", "and" glued to a number or
    // unit, and "and" with no following component
    // stay not-a-count. All compound rules stand
    // (order, at most once, fraction on the last
    // component only, exact to a thousandth);
    // only duration flags convert — a conjoined
    // compound on "--vr-frames" stays
    // not-a-count. Past cap named over-cap, never
    // overflow ("999999h and 0m"); "0m and 0s"
    // keeps named zero error naming the value as
    // typed.
    // M19.114: compound components may be
    // separated by a comma, optionally followed
    // by "and" (Oxford style)
    // ("--vr-seconds=1 minute, 30 seconds" is 90
    // seconds, "--vr-minutes=1m, and 30s" is 1.5
    // minutes, "10m, 0s" is either cap) — the
    // punctuated list form beside the spaced and
    // conjoined forms. The comma sits between
    // components only: after a unit, before the
    // next component, spaces/tabs allowed around
    // the comma and around the optional "and",
    // but "and" still needs spaces/tabs on each
    // side. A leading, trailing, or doubled
    // comma, a comma glued inside a component
    // (between number and unit), a comma with no
    // following component, and comma+"and" with
    // no following component stay not-a-count; a
    // comma inside the digits stays thousands
    // grouping ("54,000"), never a separator.
    // All compound rules stand (order, at most
    // once, fraction on the last component only,
    // exact to a thousandth); only duration flags
    // convert — a comma compound on
    // "--vr-frames" stays not-a-count. Past cap
    // named over-cap, never overflow
    // ("999999h, 0m"); "0m, 0s" keeps named zero
    // error naming the value as typed.
    // M19.115: compound components may be
    // separated by a plus sign
    // ("--vr-seconds=1 minute + 30 seconds" is 90
    // seconds, "--vr-minutes=1m+30s" is 1.5
    // minutes, "10m+0s" is either cap) — the
    // additive form beside the spaced, conjoined,
    // and comma forms. The plus sits between
    // components only: after a unit, before the
    // next component's digits, spaces/tabs
    // allowed around it. A leading plus stays
    // the value's sign, never a separator; a
    // trailing or doubled plus, a plus glued
    // inside a component (between number and
    // unit, "1+ m30s"), a plus with no following
    // component, and plus mixed with comma or
    // "and" stay not-a-count. All compound rules
    // stand (order, at most once, fraction on
    // the last component only, exact to a
    // thousandth); only duration flags convert
    // — a plus compound on "--vr-frames" stays
    // not-a-count. Past cap named over-cap,
    // never overflow ("999999h+0m"); "0m+0s"
    // keeps named zero error naming the value
    // as typed.
    // M19.116: compound components may be
    // separated by a semicolon
    // ("--vr-seconds=1 minute; 30 seconds" is 90
    // seconds, "--vr-minutes=1m;30s" is 1.5
    // minutes, "10m;0s" is either cap) — the
    // punctuated form beside the comma and plus
    // forms. The semicolon sits between
    // components only: after a unit, before the
    // next component's digits, spaces/tabs
    // allowed around it. A leading, trailing,
    // or doubled semicolon, a semicolon glued
    // inside a component (between number and
    // unit, "1; m30s"), a semicolon with no
    // following component, and semicolon mixed
    // with comma, plus, or "and" stay
    // not-a-count. All compound rules stand
    // (order, at most once, fraction on the
    // last component only, exact to a
    // thousandth); only duration flags convert
    // — a semicolon compound on "--vr-frames"
    // stays not-a-count. Past cap named
    // over-cap, never overflow ("999999h;0m");
    // "0m;0s" keeps named zero error naming the
    // value as typed.
    // M19.117: compound components may be
    // separated by an ampersand
    // ("--vr-seconds=1 minute & 30 seconds" is
    // 90 seconds, "--vr-minutes=1m&30s" is 1.5
    // minutes, "10m&0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // and semicolon forms. The ampersand sits
    // between components only: after a unit,
    // before the next component's digits,
    // spaces/tabs allowed around it. A leading,
    // trailing, or doubled ampersand, an
    // ampersand glued inside a component
    // (between number and unit, "1& m30s"), an
    // ampersand with no following component,
    // and ampersand mixed with comma, plus,
    // semicolon, or "and" stay not-a-count. All
    // compound rules stand (order, at most
    // once, fraction on the last component
    // only, exact to a thousandth); only
    // duration flags convert — an ampersand
    // compound on "--vr-frames" stays
    // not-a-count. Past cap named over-cap,
    // never overflow ("999999h&0m"); "0m&0s"
    // keeps named zero error naming the value
    // as typed.
    // M19.118: compound components may be
    // separated by a pipe
    // ("--vr-seconds=1 minute | 30 seconds" is
    // 90 seconds, "--vr-minutes=1m|30s" is 1.5
    // minutes, "10m|0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, and ampersand forms. The pipe
    // sits between components only: after a
    // unit, before the next component's digits,
    // spaces/tabs allowed around it. A leading,
    // trailing, or doubled pipe, a pipe glued
    // inside a component (between number and
    // unit, "1| m30s"), a pipe with no following
    // component, and pipe mixed with comma,
    // plus, semicolon, ampersand, or "and" stay
    // not-a-count. All compound rules stand
    // (order, at most once, fraction on the
    // last component only, exact to a
    // thousandth); only duration flags convert
    // — a pipe compound on "--vr-frames" stays
    // not-a-count. Past cap named over-cap,
    // never overflow ("999999h|0m"); "0m|0s"
    // keeps named zero error naming the value
    // as typed.
    // M19.119: compound components may be
    // separated by a hyphen
    // ("--vr-seconds=1 minute - 30 seconds" is
    // 90 seconds, "--vr-minutes=1m-30s" is 1.5
    // minutes, "10m-0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, and pipe forms. The
    // hyphen sits between components only:
    // after a unit, before the next component's
    // digits, spaces/tabs allowed around it. A
    // leading hyphen stays the value's sign,
    // never a separator; a trailing or doubled
    // hyphen, a hyphen glued inside a component
    // (between number and unit, "1- m30s"), a
    // hyphen with no following component, and
    // hyphen mixed with comma, plus, semicolon,
    // ampersand, pipe, or "and" stay
    // not-a-count. All compound rules stand
    // (order, at most once, fraction on the
    // last component only, exact to a
    // thousandth); only duration flags convert
    // — a hyphen compound on "--vr-frames"
    // stays not-a-count. Past cap named
    // over-cap, never overflow ("999999h-0m");
    // "0m-0s" keeps named zero error naming the
    // value as typed.
    // M19.120: compound components may be
    // separated by a slash
    // ("--vr-seconds=1 minute / 30 seconds" is
    // 90 seconds, "--vr-minutes=1m/30s" is 1.5
    // minutes, "10m/0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, and hyphen
    // forms. The slash sits between components
    // only: after a unit, before the next
    // component's digits, spaces/tabs allowed
    // around it. A leading, trailing, or doubled
    // slash, a slash glued inside a component
    // (between number and unit, "1/ m30s"), a
    // slash with no following component, and
    // slash mixed with comma, plus, semicolon,
    // ampersand, pipe, hyphen, or "and" stay
    // not-a-count. All compound rules stand
    // (order, at most once, fraction on the
    // last component only, exact to a
    // thousandth); only duration flags convert
    // — a slash compound on "--vr-frames" stays
    // not-a-count. A plain ratio ("3/2", M19.86)
    // has no unit before its slash, so it never
    // enters the compound parse and keeps its
    // ratio meaning unchanged. Past cap named
    // over-cap, never overflow ("999999h/0m");
    // "0m/0s" keeps named zero error naming the
    // value as typed.
    // M19.121: compound components may be
    // separated by a backslash
    // ("--vr-seconds=1 minute \ 30 seconds" is
    // 90 seconds, "--vr-minutes=1m\30s" is 1.5
    // minutes, "10m\0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, and
    // slash forms. The backslash sits between
    // components only: after a unit, before the
    // next component's digits, spaces/tabs
    // allowed around it; before a digit it is
    // literal under the Windows quoting rules
    // (M19.71), so it reaches the value as
    // typed. A leading, trailing, or doubled
    // backslash, a backslash glued inside a
    // component (between number and unit,
    // "1\ m30s"), a backslash with no following
    // component, and backslash mixed with comma,
    // plus, semicolon, ampersand, pipe, hyphen,
    // slash, or "and" stay not-a-count. All
    // compound rules stand (order, at most once,
    // fraction on the last component only, exact
    // to a thousandth); only duration flags
    // convert — a backslash compound on
    // "--vr-frames" stays not-a-count. Past cap
    // named over-cap, never overflow
    // ("999999h\0m"); "0m\0s" keeps named zero
    // error naming the value as typed.
    // M19.122: compound components may be
    // separated by a colon
    // ("--vr-seconds=1 minute : 30 seconds" is
    // 90 seconds, "--vr-minutes=1m:30s" is 1.5
    // minutes, "10m:0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // and backslash forms. The colon sits
    // between components only: after a unit,
    // before the next component's digits,
    // spaces/tabs allowed around it. A leading,
    // trailing, or doubled colon, a colon glued
    // inside a component (between number and
    // unit, "1: m30s"), a colon with no
    // following component, and colon mixed with
    // comma, plus, semicolon, ampersand, pipe,
    // hyphen, slash, backslash, or "and" stay
    // not-a-count. All compound rules stand
    // (order, at most once, fraction on the last
    // component only, exact to a thousandth);
    // only duration flags convert — a colon
    // compound on "--vr-frames" stays
    // not-a-count. A plain clock duration
    // ("1:30", M19.88) has no unit before its
    // colon, so it never enters the compound
    // parse and keeps its clock meaning
    // unchanged. Past cap named over-cap, never
    // overflow ("999999h:0m"); "0m:0s" keeps
    // named zero error naming the value as
    // typed.
    // M19.123: compound components may be
    // separated by an underscore
    // ("--vr-seconds=1 minute _ 30 seconds" is
    // 90 seconds, "--vr-minutes=1m_30s" is 1.5
    // minutes, "10m_0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, and colon forms. The underscore
    // sits between components only: after a
    // unit, before the next component's digits,
    // spaces/tabs allowed around it. A leading,
    // trailing, or doubled underscore, an
    // underscore glued inside a component
    // (between number and unit, "1_ m30s"), an
    // underscore with no following component,
    // and underscore mixed with comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, or "and" stay
    // not-a-count. All compound rules stand
    // (order, at most once, fraction on the last
    // component only, exact to a thousandth);
    // only duration flags convert — an
    // underscore compound on "--vr-frames"
    // stays not-a-count. Underscore digit
    // grouping in a plain count ("54_000",
    // M19.76) has no unit before its underscore,
    // so it never enters the compound parse and
    // keeps its grouping meaning unchanged; a
    // misgrouped plain count ("6_0") stays
    // not-a-count. Past cap named over-cap,
    // never overflow ("999999h_0m"); "0m_0s"
    // keeps named zero error naming the value
    // as typed.
    // M19.124: compound components may be
    // separated by a tilde
    // ("--vr-seconds=1 minute ~ 30 seconds" is
    // 90 seconds, "--vr-minutes=1m~30s" is 1.5
    // minutes, "10m~0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, and underscore forms.
    // The tilde sits between components only:
    // after a unit, before the next component's
    // digits, spaces/tabs allowed around it. A
    // leading, trailing, or doubled tilde, a
    // tilde glued inside a component (between
    // number and unit, "1~ m30s"), a tilde with
    // no following component, and tilde mixed
    // with comma, plus, semicolon, ampersand,
    // pipe, hyphen, slash, backslash, colon,
    // underscore, or "and" stay not-a-count.
    // All compound rules stand (order, at most
    // once, fraction on the last component
    // only, exact to a thousandth); only
    // duration flags convert — a tilde compound
    // on "--vr-frames" stays not-a-count. Past
    // cap named over-cap, never overflow
    // ("999999h~0m"); "0m~0s" keeps named zero
    // error naming the value as typed.
    // M19.125: compound components may be
    // separated by a caret
    // ("--vr-seconds=1 minute ^ 30 seconds" is
    // 90 seconds, "--vr-minutes=1m^30s" is 1.5
    // minutes, "10m^0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, and tilde
    // forms. The caret sits between components
    // only: after a unit, before the next
    // component's digits, spaces/tabs allowed
    // around it. A leading, trailing, or doubled
    // caret, a caret glued inside a component
    // (between number and unit, "1^ m30s"), a
    // caret with no following component, and
    // caret mixed with comma, plus, semicolon,
    // ampersand, pipe, hyphen, slash, backslash,
    // colon, underscore, tilde, or "and" stay
    // not-a-count. All compound rules stand
    // (order, at most once, fraction on the last
    // component only, exact to a thousandth);
    // only duration flags convert — a caret
    // compound on "--vr-frames" stays
    // not-a-count. Past cap named over-cap,
    // never overflow ("999999h^0m"); "0m^0s"
    // keeps named zero error naming the value
    // as typed.
    // M19.126: compound components may be
    // separated by an asterisk
    // ("--vr-seconds=1 minute * 30 seconds" is
    // 90 seconds, "--vr-minutes=1m*30s" is 1.5
    // minutes, "10m*0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, and
    // caret forms. The asterisk sits between
    // components only: after a unit, before the
    // next component's digits, spaces/tabs
    // allowed around it. A leading, trailing,
    // or doubled asterisk, an asterisk glued
    // inside a component (between number and
    // unit, "1* m30s"), an asterisk with no
    // following component, and asterisk mixed
    // with comma, plus, semicolon, ampersand,
    // pipe, hyphen, slash, backslash, colon,
    // underscore, tilde, caret, or "and" stay
    // not-a-count. All compound rules stand
    // (order, at most once, fraction on the last
    // component only, exact to a thousandth);
    // only duration flags convert — an asterisk
    // compound on "--vr-frames" stays
    // not-a-count. Past cap named over-cap,
    // never overflow ("999999h*0m"); "0m*0s"
    // keeps named zero error naming the value
    // as typed.
    // M19.127: compound components may be
    // separated by a percent sign
    // ("--vr-seconds=1 minute % 30 seconds" is
    // 90 seconds, "--vr-minutes=1m%30s" is 1.5
    // minutes, "10m%0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // and asterisk forms. The percent sign sits
    // between components only: after a unit,
    // before the next component's digits,
    // spaces/tabs allowed around it. A leading,
    // trailing, or doubled percent sign, a
    // percent sign glued inside a component
    // (between number and unit, "1% m30s"), a
    // percent sign with no following component,
    // and percent sign mixed with comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, or "and" stay not-a-count. All
    // compound rules stand (order, at most once,
    // fraction on the last component only, exact
    // to a thousandth); only duration flags
    // convert — a percent compound on
    // "--vr-frames" stays not-a-count. Past cap
    // named over-cap, never overflow
    // ("999999h%0m"); "0m%0s" keeps named zero
    // error naming the value as typed.
    // M19.128: compound components may be
    // separated by a hash sign
    // ("--vr-seconds=1 minute # 30 seconds" is
    // 90 seconds, "--vr-minutes=1m#30s" is 1.5
    // minutes, "10m#0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, and percent forms. The hash sign
    // sits between components only: after a unit,
    // before the next component's digits,
    // spaces/tabs allowed around it. A leading,
    // trailing, or doubled hash sign, a hash sign
    // glued inside a component (between number
    // and unit, "1# m30s"), a hash sign with no
    // following component, and hash sign mixed
    // with comma, plus, semicolon, ampersand,
    // pipe, hyphen, slash, backslash, colon,
    // underscore, tilde, caret, asterisk,
    // percent, or "and" stay not-a-count. All
    // compound rules stand (order, at most once,
    // fraction on the last component only, exact
    // to a thousandth); only duration flags
    // convert — a hash compound on
    // "--vr-frames" stays not-a-count. Past cap
    // named over-cap, never overflow
    // ("999999h#0m"); "0m#0s" keeps named zero
    // error naming the value as typed.
    // M19.129: compound components may be
    // separated by an at sign
    // ("--vr-seconds=1 minute @ 30 seconds" is
    // 90 seconds, "--vr-minutes=1m@30s" is 1.5
    // minutes, "10m@0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, and hash forms. The at
    // sign sits between components only: after a
    // unit, before the next component's digits,
    // spaces/tabs allowed around it. A leading,
    // trailing, or doubled at sign, an at sign
    // glued inside a component (between number
    // and unit, "1@ m30s"), an at sign with no
    // following component, and at sign mixed
    // with comma, plus, semicolon, ampersand,
    // pipe, hyphen, slash, backslash, colon,
    // underscore, tilde, caret, asterisk,
    // percent, hash, or "and" stay not-a-count.
    // All compound rules stand (order, at most
    // once, fraction on the last component only,
    // exact to a thousandth); only duration
    // flags convert — an at-sign compound on
    // "--vr-frames" stays not-a-count. Past cap
    // named over-cap, never overflow
    // ("999999h@0m"); "0m@0s" keeps named zero
    // error naming the value as typed.
    // M19.130: compound components may be
    // separated by an exclamation mark
    // ("--vr-seconds=1 minute ! 30 seconds" is
    // 90 seconds, "--vr-minutes=1m!30s" is 1.5
    // minutes, "10m!0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, and at-sign forms.
    // The exclamation mark sits between
    // components only: after a unit, before the
    // next component's digits, spaces/tabs
    // allowed around it. A leading, trailing, or
    // doubled exclamation mark, one glued inside
    // a component (between number and unit,
    // "1! m30s"), one with no following
    // component, and exclamation mixed with
    // comma, plus, semicolon, ampersand, pipe,
    // hyphen, slash, backslash, colon,
    // underscore, tilde, caret, asterisk,
    // percent, hash, at sign, or "and" stay
    // not-a-count. All compound rules stand
    // (order, at most once, fraction on the last
    // component only, exact to a thousandth);
    // only duration flags convert — an
    // exclamation compound on "--vr-frames"
    // stays not-a-count. Past cap named
    // over-cap, never overflow ("999999h!0m");
    // "0m!0s" keeps named zero error naming the
    // value as typed.
    // M19.131: compound components may be
    // separated by a question mark
    // ("--vr-seconds=1 minute ? 30 seconds" is
    // 90 seconds, "--vr-minutes=1m?30s" is 1.5
    // minutes, "10m?0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, at-sign, and
    // exclamation forms.
    // The question mark sits between
    // components only: after a unit, before the
    // next component's digits, spaces/tabs
    // allowed around it. A leading, trailing, or
    // doubled question mark, one glued inside
    // a component (between number and unit,
    // "1? m30s"), one with no following
    // component, and question mixed with
    // comma, plus, semicolon, ampersand, pipe,
    // hyphen, slash, backslash, colon,
    // underscore, tilde, caret, asterisk,
    // percent, hash, at sign, exclamation
    // mark, or "and" stay
    // not-a-count. All compound rules stand
    // (order, at most once, fraction on the last
    // component only, exact to a thousandth);
    // only duration flags convert — a
    // question compound on "--vr-frames"
    // stays not-a-count. Past cap named
    // over-cap, never overflow ("999999h?0m");
    // "0m?0s" keeps named zero error naming the
    // value as typed.
    // M19.132: compound components may be
    // separated by a dollar sign
    // ("--vr-seconds=1 minute $ 30 seconds" is
    // 90 seconds, "--vr-minutes=1m$30s" is 1.5
    // minutes, "10m$0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, at-sign,
    // exclamation, and question forms.
    // The dollar sign sits between
    // components only: after a unit, before the
    // next component's digits, spaces/tabs
    // allowed around it. A leading, trailing, or
    // doubled dollar sign, one glued inside
    // a component (between number and unit,
    // "1$ m30s"), one with no following
    // component, and dollar-sign mixed with
    // comma, plus, semicolon, ampersand, pipe,
    // hyphen, slash, backslash, colon,
    // underscore, tilde, caret, asterisk,
    // percent, hash, at sign, exclamation
    // mark, question mark, or "and" stay
    // not-a-count. All compound rules stand
    // (order, at most once, fraction on the last
    // component only, exact to a thousandth);
    // only duration flags convert — a
    // dollar-sign compound on "--vr-frames"
    // stays not-a-count. Past cap named
    // over-cap, never overflow ("999999h$0m");
    // "0m$0s" keeps named zero error naming the
    // value as typed.
    // M19.133: compound components may be
    // separated by an equals sign
    // ("--vr-seconds=1 minute = 30 seconds" is
    // 90 seconds, "--vr-minutes=1m=30s" is 1.5
    // minutes, "10m=0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, at-sign,
    // exclamation, question, and dollar-sign
    // forms. Only an equals sign inside the
    // value counts: the flag's own "=" is split
    // off at the first "=" before this parse.
    // The equals sign sits between
    // components only: after a unit, before the
    // next component's digits, spaces/tabs
    // allowed around it. A leading, trailing, or
    // doubled equals sign, one glued inside
    // a component (between number and unit,
    // "1= m30s"), one with no following
    // component, and equals-sign mixed with
    // comma, plus, semicolon, ampersand, pipe,
    // hyphen, slash, backslash, colon,
    // underscore, tilde, caret, asterisk,
    // percent, hash, at sign, exclamation
    // mark, question mark, dollar sign, or
    // "and" stay not-a-count. All compound
    // rules stand (order, at most once,
    // fraction on the last component only,
    // exact to a thousandth); only duration
    // flags convert — an equals-sign compound
    // on "--vr-frames" stays not-a-count. Past
    // cap named over-cap, never overflow
    // ("999999h=0m"); "0m=0s" keeps named zero
    // error naming the value as typed.
    // M19.134: compound components may be
    // separated by a less-than sign
    // ("--vr-seconds=1 minute < 30 seconds" is
    // 90 seconds, "--vr-minutes=1m<30s" is 1.5
    // minutes, "10m<0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, at-sign,
    // exclamation, question, dollar-sign, and
    // equals-sign forms. The less-than sign
    // sits between components only: after a
    // unit, before the next component's digits,
    // spaces/tabs allowed around it. A leading,
    // trailing, or doubled less-than sign, one
    // glued inside a component (between number
    // and unit, "1< m30s"), one with no
    // following component, and less-than-sign
    // mixed with comma, plus, semicolon,
    // ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde,
    // caret, asterisk, percent, hash, at sign,
    // exclamation mark, question mark, dollar
    // sign, equals sign, or "and" stay
    // not-a-count. All compound rules stand
    // (order, at most once, fraction on the last
    // component only, exact to a thousandth);
    // only duration flags convert — a
    // less-than-sign compound on "--vr-frames"
    // stays not-a-count. Past cap named
    // over-cap, never overflow
    // ("999999h<0m"); "0m<0s" keeps named zero
    // error naming the value as typed.
    // M19.135: compound components may be
    // separated by a greater-than sign
    // ("--vr-seconds=1 minute > 30 seconds" is
    // 90 seconds, "--vr-minutes=1m>30s" is 1.5
    // minutes, "10m>0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, at-sign,
    // exclamation, question, dollar-sign,
    // equals-sign, and less-than-sign forms. The
    // greater-than sign sits between components
    // only: after a unit, before the next
    // component's digits, spaces/tabs allowed
    // around it. A leading, trailing, or doubled
    // greater-than sign, one glued inside a
    // component (between number and unit,
    // "1> m30s"), one with no following
    // component, and greater-than-sign mixed
    // with comma, plus, semicolon, ampersand,
    // pipe, hyphen, slash, backslash, colon,
    // underscore, tilde, caret, asterisk,
    // percent, hash, at sign, exclamation mark,
    // question mark, dollar sign, equals sign,
    // less-than sign, or "and" stay
    // not-a-count. All compound rules stand
    // (order, at most once, fraction on the last
    // component only, exact to a thousandth);
    // only duration flags convert — a
    // greater-than-sign compound on
    // "--vr-frames" stays not-a-count. Past cap
    // named over-cap, never overflow
    // ("999999h>0m"); "0m>0s" keeps named zero
    // error naming the value as typed.
    // M19.136: compound components may be
    // separated by a backtick
    // ("--vr-seconds=1 minute ` 30 seconds" is
    // 90 seconds, "--vr-minutes=1m`30s" is 1.5
    // minutes, "10m`0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, at-sign,
    // exclamation, question, dollar-sign,
    // equals-sign, less-than-sign, and
    // greater-than-sign forms. The backtick
    // sits between components only: after a unit,
    // before the next component's digits,
    // spaces/tabs allowed around it. A leading,
    // trailing, or doubled backtick, one glued
    // inside a component (between number and
    // unit, "1` m30s"), one with no following
    // component, and backtick mixed with comma,
    // plus, semicolon, ampersand, pipe, hyphen,
    // slash, backslash, colon, underscore,
    // tilde, caret, asterisk, percent, hash,
    // at sign, exclamation mark, question mark,
    // dollar sign, equals sign, less-than sign,
    // greater-than sign, or "and" stay
    // not-a-count. All compound rules stand
    // (order, at most once, fraction on the last
    // component only, exact to a thousandth);
    // only duration flags convert — a backtick
    // compound on "--vr-frames" stays
    // not-a-count. Past cap named over-cap,
    // never overflow ("999999h`0m"); "0m`0s"
    // keeps named zero error naming the value
    // as typed.
    // M19.137: compound components may be
    // separated by a single quote
    // ("--vr-seconds=1 minute ' 30 seconds" is
    // 90 seconds, "--vr-minutes=1m'30s" is 1.5
    // minutes, "10m'0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, at-sign,
    // exclamation, question, dollar-sign,
    // equals-sign, less-than-sign,
    // greater-than-sign, and backtick forms. The
    // single quote sits between components only:
    // after a unit, before the next component's
    // digits, spaces/tabs allowed around it. A
    // leading, trailing, or doubled single
    // quote, one glued inside a component
    // (between number and unit, "1' m30s"), one
    // with no following component, and single
    // quote mixed with comma, plus, semicolon,
    // ampersand, pipe, hyphen, slash, backslash,
    // colon, underscore, tilde, caret, asterisk,
    // percent, hash, at sign, exclamation mark,
    // question mark, dollar sign, equals sign,
    // less-than sign, greater-than sign,
    // backtick, or "and" stay not-a-count. All
    // compound rules stand (order, at most once,
    // fraction on the last component only, exact
    // to a thousandth); only duration flags
    // convert — a single-quote compound on
    // "--vr-frames" stays not-a-count. Past cap
    // named over-cap, never overflow
    // ("999999h'0m"); "0m'0s" keeps named zero
    // error naming the value as typed.
    // M19.138: compound components may be
    // separated by a double quote
    // ("--vr-seconds=1 minute " 30 seconds" is
    // 90 seconds, "--vr-minutes=1m"30s" is 1.5
    // minutes, "10m"0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, at-sign,
    // exclamation, question, dollar-sign,
    // equals-sign, less-than-sign,
    // greater-than-sign, backtick, and
    // single-quote forms. The double quote sits
    // between components only: after a unit,
    // before the next component's digits,
    // spaces/tabs allowed around it. A leading,
    // trailing, or doubled double quote, one
    // glued inside a component (between number
    // and unit, "1" m30s"), one with no
    // following component, and double quote
    // mixed with comma, plus, semicolon,
    // ampersand, pipe, hyphen, slash, backslash,
    // colon, underscore, tilde, caret, asterisk,
    // percent, hash, at sign, exclamation mark,
    // question mark, dollar sign, equals sign,
    // less-than sign, greater-than sign,
    // backtick, single quote, or "and" stay
    // not-a-count. All compound rules stand
    // (order, at most once, fraction on the last
    // component only, exact to a thousandth);
    // only duration flags convert — a
    // double-quote compound on "--vr-frames"
    // stays not-a-count. Past cap named
    // over-cap, never overflow ("999999h"0m");
    // "0m"0s" keeps named zero error naming the
    // value as typed.
    // M19.139: compound components may be
    // separated by an open parenthesis
    // ("--vr-seconds=1 minute ( 30 seconds" is
    // 90 seconds, "--vr-minutes=1m(30s" is 1.5
    // minutes, "10m(0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, at-sign,
    // exclamation, question, dollar-sign,
    // equals-sign, less-than-sign,
    // greater-than-sign, backtick, single-quote,
    // and double-quote forms. The open
    // parenthesis sits between components only:
    // after a unit, before the next component's
    // digits, spaces/tabs allowed around it. A
    // leading, trailing, or doubled open
    // parenthesis, one glued inside a component
    // (between number and unit, "1( m30s"), one
    // with no following component, and open
    // parenthesis mixed with comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, at sign,
    // exclamation mark, question mark, dollar
    // sign, equals sign, less-than sign,
    // greater-than sign, backtick, single quote,
    // double quote, or "and" stay not-a-count.
    // All compound rules stand (order, at most
    // once, fraction on the last component only,
    // exact to a thousandth); only duration
    // flags convert — an open-paren compound on
    // "--vr-frames" stays not-a-count. Past cap
    // named over-cap, never overflow
    // ("999999h(0m"); "0m(0s" keeps named zero
    // error naming the value as typed.
    // M19.140: compound components may be
    // separated by a close parenthesis
    // ("--vr-seconds=1 minute ) 30 seconds" is
    // 90 seconds, "--vr-minutes=1m)30s" is 1.5
    // minutes, "10m)0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, at-sign,
    // exclamation, question, dollar-sign,
    // equals-sign, less-than-sign,
    // greater-than-sign, backtick, single-quote,
    // double-quote, and open-parenthesis
    // forms. The close parenthesis sits
    // between components only: after a unit,
    // before the next component's digits,
    // spaces/tabs allowed around it. A
    // leading, trailing, or doubled close
    // parenthesis, one glued inside a component
    // (between number and unit, "1) m30s"), one
    // with no following component, and close
    // parenthesis mixed with comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, at sign,
    // exclamation mark, question mark, dollar
    // sign, equals sign, less-than sign,
    // greater-than sign, backtick, single quote,
    // double quote, open parenthesis, or
    // "and" stay not-a-count.
    // All compound rules stand (order, at most
    // once, fraction on the last component only,
    // exact to a thousandth); only duration
    // flags convert — a close-paren compound on
    // "--vr-frames" stays not-a-count. Past cap
    // named over-cap, never overflow
    // ("999999h)0m"); "0m)0s" keeps named zero
    // error naming the value as typed.
    // M19.141: compound components may be
    // separated by an open bracket
    // ("--vr-seconds=1 minute [ 30 seconds" is
    // 90 seconds, "--vr-minutes=1m[30s" is 1.5
    // minutes, "10m[0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, at-sign,
    // exclamation, question, dollar-sign,
    // equals-sign, less-than-sign,
    // greater-than-sign, backtick, single-quote,
    // double-quote, open-parenthesis, and
    // close-parenthesis forms. The open bracket sits
    // between components only: after a unit,
    // before the next component's digits,
    // spaces/tabs allowed around it. A
    // leading, trailing, or doubled close
    // parenthesis, one glued inside a component
    // (between number and unit, "1[ m30s"), one
    // with no following component, and close
    // parenthesis mixed with comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, at sign,
    // exclamation mark, question mark, dollar
    // sign, equals sign, less-than sign,
    // greater-than sign, backtick, single quote,
    // double quote, open parenthesis, close
    // parenthesis, or "and" stay not-a-count.
    // All compound rules stand (order, at most
    // once, fraction on the last component only,
    // exact to a thousandth); only duration
    // flags convert — an open-bracket compound on
    // "--vr-frames" stays not-a-count. Past cap
    // named over-cap, never overflow
    // ("999999h[0m"); "0m[0s" keeps named zero
    // error naming the value as typed.
    // M19.142: compound components may be
    // separated by a close bracket
    // ("--vr-seconds=1 minute ] 30 seconds" is
    // 90 seconds, "--vr-minutes=1m]30s" is 1.5
    // minutes, "10m]0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, at-sign,
    // exclamation, question, dollar-sign,
    // equals-sign, less-than-sign,
    // greater-than-sign, backtick, single-quote,
    // double-quote, open-parenthesis,
    // close-parenthesis, and open-bracket forms.
    // The close bracket sits between components
    // only: after a unit, before the next
    // component's digits, spaces/tabs allowed
    // around it. A leading, trailing, or doubled
    // close bracket, one glued inside a
    // component (between number and unit,
    // "1] m30s"), one with no following
    // component, and close bracket mixed with
    // comma, plus, semicolon, ampersand, pipe,
    // hyphen, slash, backslash, colon,
    // underscore, tilde, caret, asterisk, percent,
    // hash, at sign, exclamation mark, question
    // mark, dollar sign, equals sign, less-than
    // sign, greater-than sign, backtick, single
    // quote, double quote, open parenthesis,
    // close parenthesis, open bracket, or "and"
    // stay not-a-count. All compound rules stand
    // (order, at most once, fraction on the last
    // component only, exact to a thousandth);
    // only duration flags convert — a
    // close-bracket compound on "--vr-frames"
    // stays not-a-count. Past cap named
    // over-cap, never overflow ("999999h]0m");
    // "0m]0s" keeps named zero error naming the
    // value as typed.
    // M19.143: compound components may be
    // separated by an open brace
    // ("--vr-seconds=1 minute { 30 seconds" is
    // 90 seconds, "--vr-minutes=1m{30s" is 1.5
    // minutes, "10m{0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, at-sign,
    // exclamation, question, dollar-sign,
    // equals-sign, less-than-sign,
    // greater-than-sign, backtick, single-quote,
    // double-quote, open-parenthesis,
    // close-parenthesis, open-bracket, and
    // close-bracket forms.
    // The open brace sits between components
    // only: after a unit, before the next
    // component's digits, spaces/tabs allowed
    // around it. A leading, trailing, or doubled
    // open brace, one glued inside a
    // component (between number and unit,
    // "1{ m30s"), one with no following
    // component, and open brace mixed with
    // comma, plus, semicolon, ampersand, pipe,
    // hyphen, slash, backslash, colon,
    // underscore, tilde, caret, asterisk, percent,
    // hash, at sign, exclamation mark, question
    // mark, dollar sign, equals sign, less-than
    // sign, greater-than sign, backtick, single
    // quote, double quote, open parenthesis,
    // close parenthesis, open bracket,
    // close bracket, or "and"
    // stay not-a-count. All compound rules stand
    // (order, at most once, fraction on the last
    // component only, exact to a thousandth);
    // only duration flags convert — a
    // open-brace compound on "--vr-frames"
    // stays not-a-count. Past cap named
    // over-cap, never overflow ("999999h{0m");
    // "0m{0s" keeps named zero error naming the
    // value as typed.
    // M19.144: compound components may be
    // separated by a close brace
    // ("--vr-seconds=1 minute } 30 seconds" is
    // 90 seconds, "--vr-minutes=1m}30s" is 1.5
    // minutes, "10m}0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, at-sign,
    // exclamation, question, dollar-sign,
    // equals-sign, less-than-sign,
    // greater-than-sign, backtick, single-quote,
    // double-quote, open-parenthesis,
    // close-parenthesis, open-bracket,
    // close-bracket, and open-brace forms.
    // The close brace sits between components
    // only: after a unit, before the next
    // component's digits, spaces/tabs allowed
    // around it. A leading, trailing, or doubled
    // close brace, one glued inside a
    // component (between number and unit,
    // "1} m30s"), one with no following
    // component, and close brace mixed with
    // comma, plus, semicolon, ampersand, pipe,
    // hyphen, slash, backslash, colon,
    // underscore, tilde, caret, asterisk, percent,
    // hash, at sign, exclamation mark, question
    // mark, dollar sign, equals sign, less-than
    // sign, greater-than sign, backtick, single
    // quote, double quote, open parenthesis,
    // close parenthesis, open bracket,
    // close bracket, open brace, or "and"
    // stay not-a-count. All compound rules stand
    // (order, at most once, fraction on the last
    // component only, exact to a thousandth);
    // only duration flags convert — a
    // close-brace compound on "--vr-frames"
    // stays not-a-count. Past cap named
    // over-cap, never overflow ("999999h}0m");
    // "0m}0s" keeps named zero error naming the
    // value as typed.
    // M19.145: compound components may be
    // separated by a period
    // ("--vr-seconds=1 minute . 30 seconds" is
    // 90 seconds, "--vr-minutes=1m.30s" is 1.5
    // minutes, "10m.0s" is either cap) — the
    // punctuated form beside the comma, plus,
    // semicolon, ampersand, pipe, hyphen, slash,
    // backslash, colon, underscore, tilde, caret,
    // asterisk, percent, hash, at-sign,
    // exclamation, question, dollar-sign,
    // equals-sign, less-than-sign,
    // greater-than-sign, backtick, single-quote,
    // double-quote, open-parenthesis,
    // close-parenthesis, open-bracket,
    // close-bracket, open-brace, and
    // close-brace forms, completing the ASCII
    // punctuation separators. The period sits
    // between components only: after a unit,
    // before the next component's digits,
    // spaces/tabs allowed around it — never a
    // decimal point, which stays inside a
    // component's number. A leading, trailing,
    // or doubled period, one glued inside a
    // component (between number and unit,
    // "1. m30s"), one with no following
    // component, and period mixed with
    // comma, plus, semicolon, ampersand, pipe,
    // hyphen, slash, backslash, colon,
    // underscore, tilde, caret, asterisk, percent,
    // hash, at sign, exclamation mark, question
    // mark, dollar sign, equals sign, less-than
    // sign, greater-than sign, backtick, single
    // quote, double quote, open parenthesis,
    // close parenthesis, open bracket, close
    // bracket, open brace, close brace, or "and"
    // stay not-a-count. All compound rules stand
    // (order, at most once, fraction on the last
    // component only, exact to a thousandth);
    // only duration flags convert — a
    // period compound on "--vr-frames"
    // stays not-a-count. Past cap named
    // over-cap, never overflow ("999999h.0m");
    // "0m.0s" keeps named zero error naming the
    // value as typed.
    // M19.146: a duration component may use the
    // article "a" or "an" (case-insensitive,
    // either article before any unit) as the
    // number one ("--vr-minutes=a minute" is 1
    // minute, "--vr-seconds=a minute" is 60
    // seconds, "a minute and 30 seconds" and
    // "a minute 30 seconds" are 90, "1 minute
    // and a second" is 61) — the way a duration
    // is typed in words. The article stands
    // where a component's digits would, with
    // spaces/tabs between it and its unit, and
    // every compound rule stands (order, at most
    // once, exact to a thousandth); only the
    // duration flags convert — an article form
    // on "--vr-frames" stays not-a-count. An
    // article with no unit ("a", "an"), one
    // glued to its unit ("aminute"), a doubled
    // article ("a a minute"), one after a number
    // ("1 a minute"), a fraction with it
    // ("a.5 minute"), one before digits
    // ("a 30 seconds"), a leading plus before it
    // ("+a minute"), and "half a minute" stay
    // not-a-count. Past the cap is the named
    // over-cap error, never an overflow
    // ("an hour" on either duration flag).
    // M19.147-M19.194: a duration component
    // may spell its number as a word, "one"
    // through "nine hundred ninety-nine
    // duoquadragintillion nine hundred ninety-nine
    // unquadragintillion nine hundred ninety-nine
    // quadragintillion nine hundred ninety-nine
    // novemtrigintillion nine hundred ninety-nine
    // octotrigintillion nine hundred ninety-nine
    // septentrigintillion nine hundred ninety-nine
    // sextrigintillion nine hundred ninety-nine
    // quinquetrigintillion nine hundred ninety-nine
    // quattuortrigintillion nine hundred ninety-nine
    // tretrigintillion nine hundred ninety-nine
    // duotrigintillion nine hundred ninety-nine
    // untrigintillion nine hundred ninety-nine
    // trigintillion nine hundred ninety-nine
    // novemvigintillion nine hundred ninety-nine
    // octovigintillion nine hundred ninety-nine
    // septenvigintillion nine hundred ninety-nine
    // sexvigintillion nine hundred ninety-nine
    // quinquavigintillion nine hundred ninety-nine
    // quattuorvigintillion nine hundred ninety-nine
    // trevigintillion nine hundred ninety-nine
    // duovigintillion nine hundred ninety-nine
    // unvigintillion nine hundred ninety-nine
    // vigintillion nine hundred ninety-nine
    // novemdecillion nine hundred ninety-nine
    // octodecillion nine hundred ninety-nine
    // septendecillion nine hundred ninety-nine
    // sexdecillion nine hundred ninety-nine
    // quindecillion nine hundred ninety-nine
    // quattuordecillion nine hundred
    // ninety-nine tredecillion nine hundred
    // ninety-nine duodecillion nine hundred
    // ninety-nine
    // undecillion nine hundred ninety-nine
    // decillion nine hundred ninety-nine
    // nonillion nine hundred ninety-nine
    // octillion nine hundred ninety-nine
    // septillion nine hundred ninety-nine
    // sextillion nine hundred ninety-nine
    // quintillion nine hundred ninety-nine
    // quadrillion nine hundred ninety-nine
    // trillion nine hundred ninety-nine
    // billion nine hundred ninety-nine
    // million nine hundred ninety-nine
    // thousand nine hundred ninety-nine"
    // (tens word alone or joined to a ones
    // word by a hyphen or spaces/tabs; a
    // ones word or article before "hundred",
    // with an optional remainder one through
    // ninety-nine after spaces/tabs or after
    // "and"; a one-to-nine-hundred-ninety-nine
    // multiplier or the article before
    // "thousand", with an optional remainder
    // one through nine hundred ninety-nine
    // after spaces/tabs or after "and"; the
    // same multiplier or article before
    // "million", with an optional remainder
    // one through nine hundred ninety-nine
    // thousand nine hundred ninety-nine
    // after spaces/tabs or after "and"; the
    // same multiplier or article before
    // "billion", with an optional remainder
    // one through nine hundred ninety-nine
    // million nine hundred ninety-nine
    // thousand nine hundred ninety-nine
    // after spaces/tabs or after "and"; the
    // same multiplier or article before
    // "trillion", with an optional remainder
    // one through nine hundred ninety-nine
    // billion nine hundred ninety-nine
    // million nine hundred ninety-nine
    // thousand nine hundred ninety-nine
    // after spaces/tabs or after "and"; the
    // same multiplier or article before
    // "quadrillion", with an optional
    // remainder one through nine hundred
    // ninety-nine trillion nine hundred
    // ninety-nine billion nine hundred
    // ninety-nine million nine hundred
    // ninety-nine thousand nine hundred
    // ninety-nine after spaces/tabs or after
    // "and"; the same multiplier or article
    // before "quintillion", with an optional
    // remainder one through nine hundred
    // ninety-nine quadrillion nine hundred
    // ninety-nine trillion nine hundred
    // ninety-nine billion nine hundred
    // ninety-nine million nine hundred
    // ninety-nine thousand nine hundred
    // ninety-nine after spaces/tabs or after
    // "and"; the same multiplier or article
    // before "sextillion", with an optional
    // remainder one through nine hundred
    // ninety-nine quintillion nine hundred
    // ninety-nine quadrillion nine hundred
    // ninety-nine trillion nine hundred
    // ninety-nine billion nine hundred
    // ninety-nine million nine hundred
    // ninety-nine thousand nine hundred
    // ninety-nine after spaces/tabs or after
    // "and"; the same multiplier or article
    // before "septillion", with an optional
    // remainder one through nine hundred
    // ninety-nine sextillion nine hundred
    // ninety-nine quintillion nine hundred
    // ninety-nine quadrillion nine hundred
    // ninety-nine trillion nine hundred
    // ninety-nine billion nine hundred
    // ninety-nine million nine hundred
    // ninety-nine thousand nine hundred
    // ninety-nine after spaces/tabs or after
    // "and"; the same multiplier or article
    // before "octillion", with an optional
    // remainder one through nine hundred
    // ninety-nine septillion nine hundred
    // ninety-nine sextillion nine hundred
    // ninety-nine quintillion nine hundred
    // ninety-nine quadrillion nine hundred
    // ninety-nine trillion nine hundred
    // ninety-nine billion nine hundred
    // ninety-nine million nine hundred
    // ninety-nine thousand nine hundred
    // ninety-nine after spaces/tabs or after
    // "and"; the same multiplier or article
    // before "nonillion", with an optional
    // remainder one through nine hundred
    // ninety-nine octillion nine hundred
    // ninety-nine septillion nine hundred
    // ninety-nine sextillion nine hundred
    // ninety-nine quintillion nine hundred
    // ninety-nine quadrillion nine hundred
    // ninety-nine trillion nine hundred
    // ninety-nine billion nine hundred
    // ninety-nine million nine hundred
    // ninety-nine thousand nine hundred
    // ninety-nine after spaces/tabs or after
    // "and"; the same multiplier or article
    // before "decillion", with an optional
    // remainder one through nine hundred
    // ninety-nine nonillion nine hundred
    // ninety-nine octillion nine hundred
    // ninety-nine septillion nine hundred
    // ninety-nine sextillion nine hundred
    // ninety-nine quintillion nine hundred
    // ninety-nine quadrillion nine hundred
    // ninety-nine trillion nine hundred
    // ninety-nine billion nine hundred
    // ninety-nine million nine hundred
    // ninety-nine thousand nine hundred
    // ninety-nine after spaces/tabs or after
    // "and"; the same multiplier or article
    // before "undecillion", with an optional
    // remainder one through nine hundred
    // ninety-nine decillion nine hundred
    // ninety-nine nonillion nine hundred
    // ninety-nine octillion nine hundred
    // ninety-nine septillion nine hundred
    // ninety-nine sextillion nine hundred
    // ninety-nine quintillion nine hundred
    // ninety-nine quadrillion nine hundred
    // ninety-nine trillion nine hundred
    // ninety-nine billion nine hundred
    // ninety-nine million nine hundred
    // ninety-nine thousand nine hundred
    // ninety-nine after spaces/tabs or after
    // "and"; the same multiplier or article
    // before "duodecillion", with an optional
    // remainder one through nine hundred
    // ninety-nine undecillion nine hundred
    // ninety-nine decillion nine hundred
    // ninety-nine nonillion nine hundred
    // ninety-nine octillion nine hundred
    // ninety-nine septillion nine hundred
    // ninety-nine sextillion nine hundred
    // ninety-nine quintillion nine hundred
    // ninety-nine quadrillion nine hundred
    // ninety-nine trillion nine hundred
    // ninety-nine billion nine hundred
    // ninety-nine million nine hundred
    // ninety-nine thousand nine hundred
    // ninety-nine after spaces/tabs or after
    // "and"; the same multiplier or article
    // before "tredecillion", with an optional
    // remainder one through nine hundred
    // ninety-nine duodecillion nine hundred
    // ninety-nine undecillion nine hundred
    // ninety-nine decillion nine hundred
    // ninety-nine nonillion nine hundred
    // ninety-nine octillion nine hundred
    // ninety-nine septillion nine hundred
    // ninety-nine sextillion nine hundred
    // ninety-nine quintillion nine hundred
    // ninety-nine quadrillion nine hundred
    // ninety-nine trillion nine hundred
    // ninety-nine billion nine hundred
    // ninety-nine million nine hundred
    // ninety-nine thousand nine hundred
    // ninety-nine after spaces/tabs or after
    // "and"; the same multiplier or article
    // before "quattuordecillion", with an
    // optional remainder one through nine
    // hundred ninety-nine tredecillion nine
    // hundred ninety-nine duodecillion nine
    // hundred ninety-nine undecillion nine
    // hundred ninety-nine decillion nine
    // hundred ninety-nine nonillion nine
    // hundred ninety-nine octillion nine
    // hundred ninety-nine septillion nine
    // hundred ninety-nine sextillion nine
    // hundred ninety-nine quintillion nine
    // hundred ninety-nine quadrillion nine
    // hundred ninety-nine trillion nine
    // hundred ninety-nine billion nine
    // hundred ninety-nine million nine
    // hundred ninety-nine thousand nine
    // hundred ninety-nine after spaces/tabs
    // or after "and"; the same multiplier or
    // article before "quindecillion", with
    // an
    // optional remainder one through nine
    // hundred ninety-nine quattuordecillion nine
    // hundred ninety-nine tredecillion nine
    // hundred ninety-nine duodecillion nine
    // hundred ninety-nine undecillion nine
    // hundred ninety-nine decillion nine
    // hundred ninety-nine nonillion nine
    // hundred ninety-nine octillion nine
    // hundred ninety-nine septillion nine
    // hundred ninety-nine sextillion nine
    // hundred ninety-nine quintillion nine
    // hundred ninety-nine quadrillion nine
    // hundred ninety-nine trillion nine
    // hundred ninety-nine billion nine
    // hundred ninety-nine million nine
    // hundred ninety-nine thousand nine
    // hundred ninety-nine after spaces/tabs
    // or after "and"; the same multiplier or
    // article before "sexdecillion", with an
    // optional remainder one through nine
    // hundred ninety-nine quindecillion nine
    // hundred ninety-nine quattuordecillion
    // nine hundred ninety-nine tredecillion
    // nine hundred ninety-nine duodecillion
    // nine hundred ninety-nine undecillion
    // nine hundred ninety-nine decillion nine
    // hundred ninety-nine nonillion nine
    // hundred ninety-nine octillion nine
    // hundred ninety-nine septillion nine
    // hundred ninety-nine sextillion nine
    // hundred ninety-nine quintillion nine
    // hundred ninety-nine quadrillion nine
    // hundred ninety-nine trillion nine
    // hundred ninety-nine billion nine
    // hundred ninety-nine million nine
    // hundred ninety-nine thousand nine
    // hundred ninety-nine after spaces/tabs
    // or after "and"; the same multiplier or
    // article before "septendecillion", with an
    // optional remainder one through nine
    // hundred ninety-nine sexdecillion nine
    // hundred ninety-nine quindecillion
    // nine hundred ninety-nine quattuordecillion
    // nine hundred ninety-nine tredecillion
    // nine hundred ninety-nine duodecillion
    // nine hundred ninety-nine undecillion nine
    // hundred ninety-nine decillion nine
    // hundred ninety-nine nonillion nine
    // hundred ninety-nine octillion nine
    // hundred ninety-nine septillion nine
    // hundred ninety-nine sextillion nine
    // hundred ninety-nine quintillion nine
    // hundred ninety-nine quadrillion nine
    // hundred ninety-nine trillion nine
    // hundred ninety-nine billion nine
    // hundred ninety-nine million nine
    // hundred ninety-nine thousand nine
    // hundred ninety-nine after spaces/tabs
    // or after "and"; the same multiplier or
    // article before "duoquadragintillion", with an
    // optional remainder one through nine
    // hundred ninety-nine unquadragintillion nine
    // hundred ninety-nine quadragintillion nine
    // hundred ninety-nine novemtrigintillion nine
    // hundred ninety-nine octotrigintillion nine
    // hundred ninety-nine septentrigintillion nine
    // hundred ninety-nine sextrigintillion nine
    // hundred ninety-nine quinquetrigintillion nine
    // hundred ninety-nine quattuortrigintillion nine
    // hundred ninety-nine tretrigintillion nine
    // hundred ninety-nine duotrigintillion nine
    // hundred ninety-nine untrigintillion nine
    // hundred ninety-nine trigintillion nine
    // hundred ninety-nine novemvigintillion nine
    // hundred ninety-nine octovigintillion nine
    // hundred ninety-nine septenvigintillion nine
    // hundred ninety-nine sexvigintillion nine
    // hundred ninety-nine quinquavigintillion nine
    // hundred ninety-nine quattuorvigintillion nine
    // hundred ninety-nine trevigintillion nine
    // hundred ninety-nine duovigintillion nine
    // hundred ninety-nine unvigintillion nine
    // hundred ninety-nine vigintillion nine
    // hundred ninety-nine novemdecillion nine
    // hundred ninety-nine octodecillion nine
    // hundred ninety-nine septendecillion nine
    // hundred ninety-nine sexdecillion nine
    // hundred ninety-nine quindecillion nine
    // hundred ninety-nine quattuordecillion
    // nine hundred ninety-nine tredecillion
    // nine hundred ninety-nine duodecillion
    // nine hundred ninety-nine undecillion nine
    // hundred ninety-nine decillion nine
    // hundred ninety-nine nonillion nine
    // hundred ninety-nine octillion nine
    // hundred ninety-nine septillion nine
    // hundred ninety-nine sextillion nine
    // hundred ninety-nine quintillion nine
    // hundred ninety-nine quadrillion nine
    // hundred ninety-nine trillion nine
    // hundred ninety-nine billion nine
    // hundred ninety-nine million nine
    // hundred ninety-nine thousand nine
    // hundred ninety-nine after spaces/tabs
    // or after "and";
    // case-insensitive),
    // beside the article form
    // ("--vr-seconds=one minute and
    // thirty-one seconds" is 91 seconds,
    // "--vr-minutes=two minutes" is 2
    // minutes, "ten minutes" is either cap).
    // The word stands where digits would,
    // spaces/tabs between it and its unit,
    // and every compound rule stands; only
    // the duration flags convert — a word
    // form on "--vr-frames" stays
    // not-a-count. A word with no unit
    // ("thirteen"), one glued to its unit
    // ("thirteenminutes"), a doubled word
    // ("thirteen thirteen seconds"), one
    // after a number ("1 thirteen seconds"),
    // a fraction with it ("thirteen.5
    // seconds"), one before digits
    // ("thirteen 30 seconds"), a leading
    // plus before it ("+thirteen seconds"),
    // a tens word joined to zero, ten, or a
    // teen word ("twenty-zero seconds",
    // "twenty-ten seconds"), a doubled or
    // spaced hyphen ("twenty--one seconds",
    // "twenty- one seconds"), a bare or
    // mis-multiplied hundred ("hundred
    // seconds", "zero hundred seconds", "ten
    // hundred seconds"), a hundred with a
    // zero or missing remainder ("one hundred
    // zero seconds", "one hundred and
    // seconds"), a bare or mis-multiplied
    // thousand ("thousand milliseconds", "ten
    // hundred thousand milliseconds"), a
    // thousand with a zero, bare-hundred,
    // article, or missing remainder ("one
    // thousand zero milliseconds", "one
    // thousand hundred milliseconds", "one
    // thousand and milliseconds"), a bare or
    // mis-multiplied million ("million
    // microseconds", "ten hundred million
    // microseconds"), a million with a zero,
    // bare-hundred, article, or missing
    // remainder ("one million zero
    // microseconds", "one million hundred
    // microseconds", "one million a thousand
    // microseconds", "one million and
    // microseconds"), a bare or
    // mis-multiplied billion ("billion
    // nanoseconds", "ten hundred billion
    // nanoseconds"), a billion with a zero,
    // bare-hundred, article, or missing
    // remainder ("one billion zero
    // nanoseconds", "one billion hundred
    // nanoseconds", "one billion a million
    // nanoseconds", "one billion and
    // nanoseconds"), a bare or
    // mis-multiplied trillion ("trillion
    // picoseconds", "ten hundred trillion
    // picoseconds"), a trillion with a zero,
    // bare-hundred, article, or missing
    // remainder ("one trillion zero
    // picoseconds", "one trillion hundred
    // picoseconds", "one trillion a billion
    // picoseconds", "one trillion and
    // picoseconds"), a bare or
    // mis-multiplied quadrillion
    // ("quadrillion femtoseconds", "ten
    // hundred quadrillion femtoseconds"), a
    // quadrillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // quadrillion zero femtoseconds", "one
    // quadrillion hundred femtoseconds", "one
    // quadrillion a trillion femtoseconds",
    // "one quadrillion and femtoseconds"), a
    // bare or mis-multiplied quintillion
    // ("quintillion attoseconds", "ten
    // hundred quintillion attoseconds"), a
    // quintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // quintillion zero attoseconds", "one
    // quintillion hundred attoseconds", "one
    // quintillion a quadrillion
    // attoseconds", "one quintillion and
    // attoseconds"), a bare or
    // mis-multiplied sextillion
    // ("sextillion zeptoseconds", "ten
    // hundred sextillion zeptoseconds"), a
    // sextillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // sextillion zero zeptoseconds", "one
    // sextillion hundred zeptoseconds", "one
    // sextillion a quintillion
    // zeptoseconds", "one sextillion and
    // zeptoseconds"), a bare or
    // mis-multiplied septillion
    // ("septillion yoctoseconds", "ten
    // hundred septillion yoctoseconds"), a
    // septillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // septillion zero yoctoseconds", "one
    // septillion hundred yoctoseconds", "one
    // septillion a sextillion
    // yoctoseconds", "one septillion and
    // yoctoseconds"), a bare or
    // mis-multiplied octillion
    // ("octillion rontoseconds", "ten
    // hundred octillion rontoseconds"), an
    // octillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // octillion zero rontoseconds", "one
    // octillion hundred rontoseconds", "one
    // octillion a septillion
    // rontoseconds", "one octillion and
    // rontoseconds"), a bare or
    // mis-multiplied nonillion
    // ("nonillion quectoseconds", "ten
    // hundred nonillion quectoseconds"), a
    // nonillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // nonillion zero quectoseconds", "one
    // nonillion hundred quectoseconds", "one
    // nonillion an octillion
    // quectoseconds", "one nonillion and
    // quectoseconds"), a bare or
    // mis-multiplied decillion
    // ("decillion quectoseconds", "ten
    // hundred decillion quectoseconds"), a
    // decillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // decillion zero quectoseconds", "one
    // decillion hundred quectoseconds", "one
    // decillion a nonillion
    // quectoseconds", "one decillion and
    // quectoseconds"), a bare or
    // mis-multiplied undecillion
    // ("undecillion quectoseconds", "ten
    // hundred undecillion quectoseconds"), a
    // undecillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // undecillion zero quectoseconds", "one
    // undecillion hundred quectoseconds", "one
    // undecillion a decillion
    // quectoseconds", "one undecillion and
    // quectoseconds"), a bare or
    // mis-multiplied duodecillion
    // ("duodecillion quectoseconds", "ten
    // hundred duodecillion quectoseconds"), a
    // duodecillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // duodecillion zero quectoseconds", "one
    // duodecillion hundred quectoseconds", "one
    // duodecillion an undecillion
    // quectoseconds", "one duodecillion and
    // quectoseconds"), a bare or
    // mis-multiplied tredecillion
    // ("tredecillion quectoseconds", "ten
    // hundred tredecillion quectoseconds"), a
    // tredecillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // tredecillion zero quectoseconds", "one
    // tredecillion hundred quectoseconds", "one
    // tredecillion a duodecillion
    // quectoseconds", "one tredecillion and
    // quectoseconds"), a bare or
    // mis-multiplied quattuordecillion
    // ("quattuordecillion quectoseconds",
    // "ten hundred quattuordecillion
    // quectoseconds"), a quattuordecillion
    // with a zero, bare-hundred, article, or
    // missing remainder ("one
    // quattuordecillion zero quectoseconds",
    // "one quattuordecillion hundred
    // quectoseconds", "one
    // quattuordecillion a tredecillion
    // quectoseconds", "one
    // quattuordecillion and
    // quectoseconds"), a bare or
    // mis-multiplied quindecillion
    // ("quindecillion quectoseconds", "ten
    // hundred quindecillion quectoseconds"), a
    // quindecillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // quindecillion zero quectoseconds", "one
    // quindecillion hundred quectoseconds",
    // "one quindecillion a quattuordecillion
    // quectoseconds", "one quindecillion and
    // quectoseconds"), a bare or
    // mis-multiplied sexdecillion
    // ("sexdecillion quectoseconds", "ten
    // hundred sexdecillion quectoseconds"), a
    // sexdecillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // sexdecillion zero quectoseconds", "one
    // sexdecillion hundred quectoseconds",
    // "one sexdecillion a quindecillion
    // quectoseconds", "one sexdecillion and
    // quectoseconds"), a bare or
    // mis-multiplied septendecillion
    // ("septendecillion quectoseconds", "ten
    // hundred septendecillion quectoseconds"), a
    // septendecillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // septendecillion zero quectoseconds", "one
    // septendecillion hundred quectoseconds",
    // "one septendecillion a sexdecillion
    // quectoseconds", "one septendecillion and
    // quectoseconds"), a bare or
    // mis-multiplied octodecillion
    // ("octodecillion quectoseconds", "ten
    // hundred octodecillion quectoseconds"), a
    // octodecillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // octodecillion zero quectoseconds", "one
    // octodecillion hundred quectoseconds",
    // "one octodecillion a septendecillion
    // quectoseconds", "one octodecillion and
    // quectoseconds"), a bare or
    // mis-multiplied novemdecillion
    // ("novemdecillion quectoseconds", "ten
    // hundred novemdecillion quectoseconds"), a
    // novemdecillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // novemdecillion zero quectoseconds", "one
    // novemdecillion hundred quectoseconds",
    // "one novemdecillion a octodecillion
    // quectoseconds", "one novemdecillion and
    // quectoseconds"), a bare or
    // mis-multiplied vigintillion
    // ("vigintillion quectoseconds", "ten
    // hundred vigintillion quectoseconds"), a
    // vigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // vigintillion zero quectoseconds", "one
    // vigintillion hundred quectoseconds",
    // "one vigintillion a novemdecillion
    // quectoseconds", "one vigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied unvigintillion
    // ("unvigintillion quectoseconds", "ten
    // hundred unvigintillion quectoseconds"), a
    // unvigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // unvigintillion zero quectoseconds", "one
    // unvigintillion hundred quectoseconds",
    // "one unvigintillion a vigintillion
    // quectoseconds", "one unvigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied duovigintillion
    // ("duovigintillion quectoseconds", "ten
    // hundred duovigintillion quectoseconds"), a
    // duovigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // duovigintillion zero quectoseconds", "one
    // duovigintillion hundred quectoseconds",
    // "one duovigintillion a unvigintillion
    // quectoseconds", "one duovigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied trevigintillion
    // ("trevigintillion quectoseconds", "ten
    // hundred trevigintillion quectoseconds"), a
    // trevigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // trevigintillion zero quectoseconds", "one
    // trevigintillion hundred quectoseconds",
    // "one trevigintillion a duovigintillion
    // quectoseconds", "one trevigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied quattuorvigintillion
    // ("quattuorvigintillion quectoseconds", "ten
    // hundred quattuorvigintillion quectoseconds"), a
    // quattuorvigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // quattuorvigintillion zero quectoseconds", "one
    // quattuorvigintillion hundred quectoseconds",
    // "one quattuorvigintillion a trevigintillion
    // quectoseconds", "one quattuorvigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied quinquavigintillion
    // ("quinquavigintillion quectoseconds", "ten
    // hundred quinquavigintillion quectoseconds"), a
    // quinquavigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // quinquavigintillion zero quectoseconds", "one
    // quinquavigintillion hundred quectoseconds",
    // "one quinquavigintillion a quattuorvigintillion
    // quectoseconds", "one quinquavigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied sexvigintillion
    // ("sexvigintillion quectoseconds", "ten
    // hundred sexvigintillion quectoseconds"), a
    // sexvigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // sexvigintillion zero quectoseconds", "one
    // sexvigintillion hundred quectoseconds",
    // "one sexvigintillion a quinquavigintillion
    // quectoseconds", "one sexvigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied septenvigintillion
    // ("septenvigintillion quectoseconds", "ten
    // hundred septenvigintillion quectoseconds"), a
    // septenvigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // septenvigintillion zero quectoseconds", "one
    // septenvigintillion hundred quectoseconds",
    // "one septenvigintillion a sexvigintillion
    // quectoseconds", "one septenvigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied octovigintillion
    // ("octovigintillion quectoseconds", "ten
    // hundred octovigintillion quectoseconds"), a
    // octovigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // octovigintillion zero quectoseconds", "one
    // octovigintillion hundred quectoseconds",
    // "one octovigintillion a septenvigintillion
    // quectoseconds", "one octovigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied novemvigintillion
    // ("novemvigintillion quectoseconds", "ten
    // hundred novemvigintillion quectoseconds"), a
    // novemvigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // novemvigintillion zero quectoseconds", "one
    // novemvigintillion hundred quectoseconds",
    // "one novemvigintillion a octovigintillion
    // quectoseconds", "one novemvigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied trigintillion
    // ("trigintillion quectoseconds", "ten
    // hundred trigintillion quectoseconds"), a
    // trigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // trigintillion zero quectoseconds", "one
    // trigintillion hundred quectoseconds",
    // "one trigintillion a novemvigintillion
    // quectoseconds", "one trigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied untrigintillion
    // ("untrigintillion quectoseconds", "ten
    // hundred untrigintillion quectoseconds"), an
    // untrigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // untrigintillion zero quectoseconds", "one
    // untrigintillion hundred quectoseconds",
    // "one untrigintillion a trigintillion
    // quectoseconds", "one untrigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied duotrigintillion
    // ("duotrigintillion quectoseconds", "ten
    // hundred duotrigintillion quectoseconds"), a
    // duotrigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // duotrigintillion zero quectoseconds", "one
    // duotrigintillion hundred quectoseconds",
    // "one duotrigintillion a untrigintillion
    // quectoseconds", "one duotrigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied tretrigintillion
    // ("tretrigintillion quectoseconds", "ten
    // hundred tretrigintillion quectoseconds"), a
    // tretrigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // tretrigintillion zero quectoseconds", "one
    // tretrigintillion hundred quectoseconds",
    // "one tretrigintillion a duotrigintillion
    // quectoseconds", "one tretrigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied quattuortrigintillion
    // ("quattuortrigintillion quectoseconds", "ten
    // hundred quattuortrigintillion quectoseconds"), a
    // quattuortrigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // quattuortrigintillion zero quectoseconds", "one
    // quattuortrigintillion hundred quectoseconds",
    // "one quattuortrigintillion a tretrigintillion
    // quectoseconds", "one quattuortrigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied quinquetrigintillion
    // ("quinquetrigintillion quectoseconds", "ten
    // hundred quinquetrigintillion quectoseconds"), a
    // quinquetrigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // quinquetrigintillion zero quectoseconds", "one
    // quinquetrigintillion hundred quectoseconds",
    // "one quinquetrigintillion a quattuortrigintillion
    // quectoseconds", "one quinquetrigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied sextrigintillion
    // ("sextrigintillion quectoseconds", "ten
    // hundred sextrigintillion quectoseconds"), a
    // sextrigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // sextrigintillion zero quectoseconds", "one
    // sextrigintillion hundred quectoseconds",
    // "one sextrigintillion a quinquetrigintillion
    // quectoseconds", "one sextrigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied septentrigintillion
    // ("septentrigintillion quectoseconds", "ten
    // hundred septentrigintillion quectoseconds"), a
    // septentrigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // septentrigintillion zero quectoseconds", "one
    // septentrigintillion hundred quectoseconds",
    // "one septentrigintillion a sextrigintillion
    // quectoseconds", "one septentrigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied octotrigintillion
    // ("octotrigintillion quectoseconds", "ten
    // hundred octotrigintillion quectoseconds"), a
    // octotrigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // octotrigintillion zero quectoseconds", "one
    // octotrigintillion hundred quectoseconds",
    // "one octotrigintillion a septentrigintillion
    // quectoseconds", "one octotrigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied novemtrigintillion
    // ("novemtrigintillion quectoseconds", "ten
    // hundred novemtrigintillion quectoseconds"), a
    // novemtrigintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // novemtrigintillion zero quectoseconds", "one
    // novemtrigintillion hundred quectoseconds",
    // "one novemtrigintillion a octotrigintillion
    // quectoseconds", "one novemtrigintillion and
    // quectoseconds"), a bare or
    // mis-multiplied quadragintillion
    // ("quadragintillion quectoseconds", "ten
    // hundred quadragintillion quectoseconds"), a
    // quadragintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // quadragintillion zero quectoseconds", "one
    // quadragintillion hundred quectoseconds",
    // "one quadragintillion a novemtrigintillion
    // quectoseconds", "one quadragintillion and
    // quectoseconds"), a bare or
    // mis-multiplied unquadragintillion
    // ("unquadragintillion quectoseconds", "ten
    // hundred unquadragintillion quectoseconds"), an
    // unquadragintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // unquadragintillion zero quectoseconds", "one
    // unquadragintillion hundred quectoseconds",
    // "one unquadragintillion a quadragintillion
    // quectoseconds", "one unquadragintillion and
    // quectoseconds"), a bare or
    // mis-multiplied duoquadragintillion
    // ("duoquadragintillion quectoseconds", "ten
    // hundred duoquadragintillion quectoseconds"), a
    // duoquadragintillion with a zero, bare-hundred,
    // article, or missing remainder ("one
    // duoquadragintillion zero quectoseconds", "one
    // duoquadragintillion hundred quectoseconds",
    // "one duoquadragintillion an unquadragintillion
    // quectoseconds", "one duoquadragintillion and
    // quectoseconds"), and words past nine
    // hundred ninety-nine duoquadragintillion nine
    // hundred ninety-nine unquadragintillion nine
    // hundred ninety-nine quadragintillion nine
    // hundred ninety-nine novemtrigintillion nine
    // hundred ninety-nine octotrigintillion nine
    // hundred ninety-nine septentrigintillion nine
    // hundred ninety-nine sextrigintillion nine
    // hundred ninety-nine quinquetrigintillion nine
    // hundred ninety-nine quattuortrigintillion nine
    // hundred ninety-nine tretrigintillion nine
    // hundred ninety-nine duotrigintillion nine
    // hundred ninety-nine untrigintillion nine
    // hundred ninety-nine trigintillion nine
    // hundred ninety-nine novemvigintillion nine
    // hundred ninety-nine octovigintillion nine
    // hundred ninety-nine septenvigintillion nine
    // hundred ninety-nine sexvigintillion nine
    // hundred ninety-nine quinquavigintillion nine
    // hundred ninety-nine quattuorvigintillion nine
    // hundred ninety-nine trevigintillion nine
    // hundred ninety-nine duovigintillion nine
    // hundred ninety-nine unvigintillion nine
    // hundred ninety-nine vigintillion nine
    // hundred ninety-nine novemdecillion nine
    // hundred ninety-nine octodecillion nine
    // hundred ninety-nine septendecillion nine
    // hundred ninety-nine sexdecillion nine
    // hundred ninety-nine quindecillion nine
    // hundred ninety-nine quattuordecillion
    // nine hundred ninety-nine tredecillion
    // nine
    // hundred ninety-nine duodecillion nine
    // hundred ninety-nine undecillion nine
    // hundred ninety-nine decillion nine
    // hundred ninety-nine nonillion nine
    // hundred ninety-nine octillion nine
    // hundred ninety-nine septillion nine
    // hundred ninety-nine sextillion nine
    // hundred ninety-nine quintillion nine
    // hundred ninety-nine quadrillion nine
    // hundred ninety-nine trillion nine
    // hundred ninety-nine billion nine
    // hundred ninety-nine million nine
    // hundred ninety-nine thousand nine
    // hundred ninety-nine or for zero ("one
    // trequadragintillion quectoseconds", "zero
    // minutes")
    // stay not-a-count. Past the cap is the
    // named over-cap error, never an
    // overflow ("twenty-one minutes", "one
    // hour", "six hundred one seconds", "one
    // thousand seconds", "six hundred one
    // million microseconds", "six hundred
    // one billion nanoseconds", "six
    // hundred one trillion picoseconds", "six
    // hundred one quadrillion femtoseconds",
    // "six hundred one quintillion
    // attoseconds", "six hundred one
    // sextillion zeptoseconds", "six
    // hundred one septillion
    // yoctoseconds", "six hundred one
    // octillion rontoseconds", "six hundred
    // one nonillion quectoseconds", "one
    // decillion quectoseconds", "one
    // undecillion quectoseconds", "one
    // duodecillion quectoseconds", "one
    // tredecillion quectoseconds", "one
    // quattuordecillion quectoseconds", "one
    // quindecillion quectoseconds", "one
    // sexdecillion quectoseconds", "one
    // septendecillion quectoseconds", "one
    // octodecillion quectoseconds", "one
    // novemdecillion quectoseconds", "one
    // vigintillion quectoseconds", "one
    // unvigintillion quectoseconds", "one
    // duovigintillion quectoseconds", "one
    // trevigintillion quectoseconds", "one
    // quattuorvigintillion quectoseconds", "one
    // quinquavigintillion quectoseconds", "one
    // sexvigintillion quectoseconds", "one
    // septenvigintillion quectoseconds", "one
    // octovigintillion quectoseconds", "one
    // novemvigintillion quectoseconds", "one
    // trigintillion quectoseconds", "one
    // untrigintillion quectoseconds", "one
    // duotrigintillion quectoseconds", "one
    // tretrigintillion quectoseconds", "one
    // quattuortrigintillion quectoseconds", "one
    // quinquetrigintillion quectoseconds", "one
    // sextrigintillion quectoseconds", "one
    // septentrigintillion quectoseconds", "one
    // octotrigintillion quectoseconds", "one
    // novemtrigintillion quectoseconds", "one
    // quadragintillion quectoseconds", "one
    // unquadragintillion quectoseconds", "one
    // duoquadragintillion quectoseconds" — even
    // the smallest duoquadragintillion form, a
    // duoquadragintillion quectoseconds, is
    // 1000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000 seconds, past
    // either cap, so every exact
    // duoquadragintillion duration is named
    // over-cap, never a count). A
    // quintillion, sextillion, septillion,
    // octillion, nonillion, decillion,
    // undecillion, duodecillion,
    // tredecillion, quattuordecillion,
    // quindecillion, sexdecillion,
    // septendecillion, octodecillion,
    // novemdecillion, vigintillion,
    // unvigintillion, duovigintillion,
    // trevigintillion, quattuorvigintillion,
    // quinquavigintillion, sexvigintillion,
    // septenvigintillion, octovigintillion,
    // novemvigintillion, trigintillion,
    // untrigintillion, duotrigintillion,
    // tretrigintillion, quattuortrigintillion,
    // quinquetrigintillion, sextrigintillion,
    // septentrigintillion, octotrigintillion,
    // novemtrigintillion, quadragintillion,
    // unquadragintillion, or duoquadragintillion
    // value overflows
    // uint64_t, so it is carried as an exact
    // digit string; a remainder breaking
    // whole-millisecond exactness ("one
    // quintillion one attoseconds", "one
    // quintillion one femtoseconds", "one
    // sextillion one zeptoseconds", "one
    // sextillion one attoseconds", "one
    // septillion one yoctoseconds", "one
    // septillion one zeptoseconds", "one
    // octillion one rontoseconds", "one
    // octillion one yoctoseconds", "one
    // nonillion one quectoseconds", "one
    // nonillion one rontoseconds", "one
    // decillion one quectoseconds", "one
    // decillion one rontoseconds", "one
    // undecillion one quectoseconds", "one
    // undecillion one rontoseconds", "one
    // duodecillion one quectoseconds", "one
    // duodecillion one rontoseconds", "one
    // tredecillion one quectoseconds", "one
    // tredecillion one rontoseconds", "one
    // quattuordecillion one quectoseconds",
    // "one quattuordecillion one
    // rontoseconds", "one quindecillion one
    // quectoseconds", "one quindecillion one
    // rontoseconds", "one sexdecillion one
    // quectoseconds", "one sexdecillion one
    // rontoseconds", "one septendecillion one
    // quectoseconds", "one septendecillion one
    // rontoseconds", "one octodecillion one
    // quectoseconds", "one octodecillion one
    // rontoseconds", "one novemdecillion one
    // quectoseconds", "one novemdecillion one
    // rontoseconds", "one vigintillion one
    // quectoseconds", "one vigintillion one
    // rontoseconds", "one unvigintillion one
    // quectoseconds", "one unvigintillion one
    // rontoseconds", "one duovigintillion one
    // quectoseconds", "one duovigintillion one
    // rontoseconds", "one trevigintillion one
    // quectoseconds", "one trevigintillion one
    // rontoseconds", "one quattuorvigintillion one
    // quectoseconds", "one quattuorvigintillion one
    // rontoseconds", "one quinquavigintillion one
    // quectoseconds", "one quinquavigintillion one
    // rontoseconds", "one sexvigintillion one
    // quectoseconds", "one sexvigintillion one
    // rontoseconds", "one septenvigintillion one
    // quectoseconds", "one septenvigintillion one
    // rontoseconds", "one octovigintillion one
    // quectoseconds", "one octovigintillion one
    // rontoseconds", "one novemvigintillion one
    // quectoseconds", "one novemvigintillion one
    // rontoseconds", "one trigintillion one
    // quectoseconds", "one trigintillion one
    // rontoseconds", "one untrigintillion one
    // quectoseconds", "one untrigintillion one
    // rontoseconds", "one duotrigintillion one
    // quectoseconds", "one duotrigintillion one
    // rontoseconds", "one tretrigintillion one
    // quectoseconds", "one tretrigintillion one
    // rontoseconds", "one quattuortrigintillion one
    // quectoseconds", "one quattuortrigintillion one
    // rontoseconds", "one quinquetrigintillion one
    // quectoseconds", "one quinquetrigintillion one
    // rontoseconds", "one sextrigintillion one
    // quectoseconds", "one sextrigintillion one
    // rontoseconds", "one septentrigintillion one
    // quectoseconds", "one septentrigintillion one
    // rontoseconds", "one octotrigintillion one
    // quectoseconds", "one octotrigintillion one
    // rontoseconds", "one novemtrigintillion one
    // quectoseconds", "one novemtrigintillion one
    // rontoseconds", "one quadragintillion one
    // quectoseconds", "one quadragintillion one
    // rontoseconds", "one unquadragintillion one
    // quectoseconds", "one unquadragintillion one
    // rontoseconds", "one duoquadragintillion one
    // quectoseconds", "one duoquadragintillion one
    // rontoseconds") stays
    // not-a-count, never saturating into
    // over-cap.
    static const char* const kFrameUnits[] = {
        "frames", "frame", "f"};
    static const char* const kSecondUnits[] = {
        "seconds", "second", "secs", "sec", "s"};
    static const char* const kMinuteUnits[] = {
        "minutes", "minute", "mins", "min", "m"};
    const auto parse_count =
        [](const std::string& value, uint32_t cap,
           uint64_t& parsed, const char* const* units,
           size_t unit_count) {
            parsed = 0;
            size_t start = 0;
            size_t end = value.size();
            while (start < end &&
                   (value[start] == ' ' ||
                    value[start] == '\t'))
                ++start;
            while (end > start &&
                   (value[end - 1] == ' ' ||
                    value[end - 1] == '\t'))
                --end;
            if (start >= end) return false;
            {
                // M19.89: ISO 8601 duration, recognised
                // before unit-suffix stripping (its own
                // designators would otherwise read as
                // suffixes) and before the plus rule
                // (the plus precedes a letter here).
                size_t iso = start;
                if (value[iso] == '+') ++iso;
                const auto upper = [](char c) {
                    return c >= 'a' && c <= 'z'
                        ? static_cast<char>(c - 'a' + 'A')
                        : c;
                };
                if (iso < end &&
                    upper(value[iso]) == 'P') {
                    const bool minutes_flag =
                        std::string(units[0]) == "minutes";
                    if (!minutes_flag &&
                        std::string(units[0]) != "seconds")
                        return false;
                    size_t k = iso + 1;
                    if (k >= end) return false;
                    int last_order = -1;
                    bool any_component = false;
                    bool in_time = false;
                    bool any_time_component = false;
                    bool fraction_seen = false;
                    uint64_t total_milli_seconds = 0;
                    while (k < end) {
                        if (fraction_seen) return false;
                        if (upper(value[k]) == 'T') {
                            if (in_time) return false;
                            in_time = true;
                            ++k;
                            if (k >= end) return false;
                            continue;
                        }
                        uint64_t whole = 0;
                        bool any_digit = false;
                        for (; k < end; ++k) {
                            const char c = value[k];
                            if (c < '0' || c > '9') break;
                            any_digit = true;
                            if (whole <= 100000)
                                whole = whole * 10 +
                                    static_cast<uint64_t>(
                                        c - '0');
                        }
                        if (!any_digit) return false;
                        std::string frac_digits;
                        if (k < end &&
                            (value[k] == '.' ||
                             value[k] == ',')) {
                            ++k;
                            for (; k < end; ++k) {
                                const char c = value[k];
                                if (c < '0' || c > '9')
                                    break;
                                frac_digits += c;
                            }
                            if (frac_digits.empty() ||
                                frac_digits.size() > 3)
                                return false;
                            fraction_seen = true;
                        }
                        if (k >= end) return false;
                        const char designator =
                            upper(value[k]);
                        // Date part (before "T"): weeks
                        // then days only — years/months
                        // have no fixed length. Time
                        // part: hours, minutes, seconds.
                        const int order =
                            !in_time
                                ? (designator == 'W' ? 0
                                   : designator == 'D' ? 1
                                                       : -1)
                                : (designator == 'H' ? 2
                                   : designator == 'M' ? 3
                                   : designator == 'S' ? 4
                                                       : -1);
                        if (order < 0 ||
                            order <= last_order)
                            return false;
                        last_order = order;
                        ++k;
                        while (frac_digits.size() < 3)
                            frac_digits += '0';
                        uint64_t frac_milli = 0;
                        for (char c : frac_digits)
                            frac_milli = frac_milli * 10 +
                                static_cast<uint64_t>(
                                    c - '0');
                        const uint64_t per_unit =
                            order == 0 ? 604800
                            : order == 1 ? 86400
                            : order == 2 ? 3600
                            : order == 3 ? 60 : 1;
                        total_milli_seconds +=
                            (whole * 1000 + frac_milli) *
                            per_unit;
                        any_component = true;
                        if (in_time)
                            any_time_component = true;
                    }
                    if (!any_component) return false;
                    if (in_time && !any_time_component)
                        return false;
                    const uint64_t cap_milli_seconds =
                        static_cast<uint64_t>(cap) *
                        (minutes_flag ? 60000 : 1000);
                    if (total_milli_seconds >
                        cap_milli_seconds) {
                        parsed =
                            (static_cast<uint64_t>(cap) +
                             1) *
                            1000;
                        return true;
                    }
                    if (minutes_flag) {
                        if (total_milli_seconds % 60 != 0)
                            return false;
                        parsed = total_milli_seconds / 60;
                    } else {
                        parsed = total_milli_seconds;
                    }
                    return true;
                }
            }
            {
                // M19.90: compound duration, recognised
                // before unit-suffix stripping (its own
                // units would otherwise read as
                // suffixes). A value that is not
                // compound-shaped falls through to the
                // existing parses untouched, so plain,
                // grouped, radix, ratio, percent, clock,
                // and own-unit-suffix counts keep their
                // exact prior behaviour.
                // M19.146-M19.194: a word number
                // at a component's start, followed
                // by spaces/tabs — the article
                // "a"/"an" or "one".."nine hundred
                // ninety-nine duoquadragintillion nine
                // hundred ninety-nine
                // unquadragintillion nine hundred
                // ninety-nine quadragintillion nine
                // hundred ninety-nine novemtrigintillion nine
                // hundred ninety-nine octotrigintillion nine
                // hundred ninety-nine
                // ninety-nine septentrigintillion nine
                // hundred ninety-nine
                // ninety-nine sextrigintillion nine
                // hundred ninety-nine
                // ninety-nine quinquetrigintillion nine
                // hundred ninety-nine
                // ninety-nine quattuortrigintillion nine
                // hundred ninety-nine
                // ninety-nine tretrigintillion nine
                // hundred ninety-nine
                // ninety-nine duotrigintillion nine
                // hundred ninety-nine
                // ninety-nine untrigintillion nine
                // hundred ninety-nine
                // trigintillion nine hundred
                // ninety-nine novemvigintillion nine
                // hundred ninety-nine
                // octovigintillion nine hundred
                // ninety-nine septenvigintillion nine
                // hundred ninety-nine sexvigintillion
                // nine hundred ninety-nine
                // quinquavigintillion nine hundred
                // ninety-nine quattuorvigintillion
                // nine hundred
                // ninety-nine trevigintillion
                // nine hundred
                // ninety-nine duovigintillion nine
                // hundred
                // ninety-nine unvigintillion nine
                // hundred
                // ninety-nine vigintillion nine
                // hundred
                // ninety-nine novemdecillion nine
                // hundred
                // ninety-nine octodecillion nine
                // hundred
                // ninety-nine septendecillion nine
                // hundred
                // ninety-nine sexdecillion nine
                // hundred ninety-nine
                // quindecillion nine hundred
                // ninety-nine quattuordecillion
                // nine hundred
                // ninety-nine tredecillion nine
                // hundred ninety-nine duodecillion
                // nine hundred ninety-nine
                // undecillion
                // nine hundred ninety-nine
                // decillion
                // nine hundred ninety-nine
                // nonillion nine hundred
                // ninety-nine octillion nine
                // hundred ninety-nine septillion
                // nine hundred ninety-nine
                // sextillion nine hundred
                // ninety-nine quintillion nine
                // ninety-nine quadrillion nine
                // hundred ninety-nine trillion nine
                // hundred ninety-nine billion nine
                // hundred ninety-nine million
                // nine hundred ninety-nine
                // thousand nine hundred
                // ninety-nine" (a tens
                // word alone or joined to a ones
                // word by one hyphen or by
                // spaces/tabs; a ones word or
                // article joined to "hundred" by
                // one hyphen or by spaces/tabs,
                // then an optional remainder
                // "one".."ninety-nine" after
                // spaces/tabs or after "and"; a
                // "one".."nine hundred
                // ninety-nine" multiplier or the
                // article joined to "thousand" by
                // one hyphen or by spaces/tabs,
                // then an optional remainder
                // "one".."nine hundred
                // ninety-nine" after spaces/tabs
                // or after "and"; the same
                // multiplier or article joined to
                // "million" by one hyphen or by
                // spaces/tabs, then an optional
                // remainder "one".."nine hundred
                // ninety-nine thousand nine
                // hundred ninety-nine" after
                // spaces/tabs or after "and"; the
                // same multiplier or article
                // joined to "billion" by one
                // hyphen or by spaces/tabs, then
                // an optional remainder
                // "one".."nine hundred
                // ninety-nine million nine
                // hundred ninety-nine thousand
                // nine hundred ninety-nine" after
                // spaces/tabs or after "and"; the
                // same multiplier or article
                // joined to "trillion" by one
                // hyphen or by spaces/tabs, then
                // an optional remainder
                // "one".."nine hundred
                // ninety-nine billion nine
                // hundred ninety-nine million nine
                // hundred ninety-nine thousand
                // nine hundred ninety-nine" after
                // spaces/tabs or after "and"; the
                // same multiplier or article
                // joined to "quadrillion" by one
                // hyphen or by spaces/tabs, then
                // an optional remainder
                // "one".."nine hundred
                // ninety-nine trillion nine
                // hundred ninety-nine billion
                // nine hundred ninety-nine
                // million nine hundred
                // ninety-nine thousand nine
                // hundred ninety-nine" after
                // spaces/tabs or after "and"; the
                // same multiplier or article
                // joined to "quintillion" by one
                // hyphen or by spaces/tabs, then
                // an optional remainder
                // "one".."nine hundred
                // ninety-nine quadrillion nine
                // hundred ninety-nine trillion
                // nine hundred ninety-nine
                // billion nine hundred
                // ninety-nine million nine
                // hundred ninety-nine thousand
                // nine hundred ninety-nine" after
                // spaces/tabs or after "and"; the
                // same multiplier or article
                // joined to "sextillion" by one
                // hyphen or by spaces/tabs, then
                // an optional remainder
                // "one".."nine hundred
                // ninety-nine quintillion nine
                // hundred ninety-nine
                // quadrillion nine hundred
                // ninety-nine trillion nine
                // hundred ninety-nine billion
                // nine hundred ninety-nine
                // million nine hundred
                // ninety-nine thousand nine
                // hundred ninety-nine" after
                // spaces/tabs or after "and"; the
                // same multiplier or article
                // joined to "septillion" by one
                // hyphen or by spaces/tabs, then
                // an optional remainder
                // "one".."nine hundred
                // ninety-nine sextillion nine
                // hundred ninety-nine
                // quintillion nine hundred
                // ninety-nine quadrillion nine
                // hundred ninety-nine trillion
                // nine hundred ninety-nine
                // billion nine hundred
                // ninety-nine million nine
                // hundred ninety-nine thousand
                // nine hundred ninety-nine" after
                // spaces/tabs or after "and"; the
                // same multiplier or article
                // joined to "octillion" by one
                // hyphen or by spaces/tabs, then
                // an optional remainder
                // "one".."nine hundred
                // ninety-nine septillion nine
                // hundred ninety-nine
                // sextillion nine hundred
                // ninety-nine quintillion nine
                // hundred ninety-nine
                // quadrillion nine hundred
                // ninety-nine trillion nine
                // hundred ninety-nine billion
                // nine hundred ninety-nine
                // million nine hundred
                // ninety-nine thousand nine
                // hundred ninety-nine" after
                // spaces/tabs or after "and"; the
                // same multiplier or article
                // joined to "nonillion" by one
                // hyphen or by spaces/tabs, then
                // an optional remainder
                // "one".."nine hundred
                // ninety-nine octillion nine
                // hundred ninety-nine
                // septillion nine hundred
                // ninety-nine sextillion nine
                // hundred ninety-nine
                // quintillion nine hundred
                // ninety-nine quadrillion nine
                // hundred ninety-nine trillion nine
                // hundred ninety-nine billion
                // nine hundred ninety-nine
                // million nine hundred
                // ninety-nine thousand nine
                // hundred ninety-nine" after
                // spaces/tabs or after "and") —
                // as (length,
                // value), or (0, 0) when there is
                // none. A glued word ("aminute",
                // "oneminute", "twentyone",
                // "onehundred", "onethousand",
                // "onemillion", "onebillion",
                // "onetrillion",
                // "onequadrillion",
                // "onequintillion",
                // "onesextillion",
                // "oneseptillion",
                // "oneoctillion",
                // "onenonillion") is
                // one word and
                // never matches, nor does a
                // longer word it prefixes
                // ("ones", "tenfold", "hundreds",
                // "thousands", "millions",
                // "billions", "trillions",
                // "quadrillions",
                // "quintillions",
                // "sextillions",
                // "septillions",
                // "octillions",
                // "nonillions"). A quintillion,
                // sextillion, septillion, octillion,
                // or nonillion form also sets
                // word_number_digits
                // to its exact digit string (its
                // value overflows uint64_t, so the
                // returned value saturates);
                // every other form clears it.
                std::string word_number_digits;
                const auto word_number_at =
                    [&value, end,
                     &word_number_digits](size_t at)
                    -> std::pair<size_t, uint64_t> {
                    word_number_digits.clear();
                    static const char* const
                        kWords[] = {
                            "a",     "an",    "one",
                            "two",   "three", "four",
                            "five",  "six",   "seven",
                            "eight", "nine",  "ten",
                            "eleven", "twelve",
                            "thirteen", "fourteen",
                            "fifteen", "sixteen",
                            "seventeen", "eighteen",
                            "nineteen", "twenty",
                            "thirty", "forty",
                            "fifty", "sixty",
                            "seventy", "eighty",
                            "ninety"};
                    static const uint64_t kValues[] =
                        {1, 1, 1, 2, 3, 4, 5,
                         6, 7, 8, 9, 10, 11, 12,
                         13, 14, 15, 16, 17, 18,
                         19, 20, 30, 40, 50, 60,
                         70, 80, 90};
                    // M19.151: a hundred word
                    // number — a ones word or the
                    // article ("a hundred", "one
                    // hundred", "nine hundred")
                    // joined to "hundred" by one
                    // hyphen or by spaces/tabs,
                    // then an optional remainder
                    // one..ninety-nine after
                    // spaces/tabs, with or without
                    // "and" ("one hundred five",
                    // "one hundred and
                    // thirty-one"). The whole form
                    // must be followed by
                    // spaces/tabs (its unit). A
                    // bare "hundred", a zero or
                    // ten multiplier, and a zero
                    // or missing remainder never
                    // match here; the multiplier
                    // alone then fails on what
                    // follows it.
                    const auto match_word =
                        [&value, end](size_t pos,
                                      const char* word) {
                            const std::string w = word;
                            if (pos + w.size() > end)
                                return false;
                            for (size_t i = 0;
                                 i < w.size(); ++i) {
                                char c = value[pos + i];
                                if (c >= 'A' && c <= 'Z')
                                    c = static_cast<char>(
                                        c - 'A' + 'a');
                                if (c != w[i])
                                    return false;
                            }
                            return true;
                        };
                    const auto under_hundred_at =
                        [&value, end, &match_word](
                            size_t pos,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        static const char* const
                            kUnder[] = {
                                "one", "two", "three",
                                "four", "five", "six",
                                "seven", "eight", "nine",
                                "ten", "eleven", "twelve",
                                "thirteen", "fourteen",
                                "fifteen", "sixteen",
                                "seventeen", "eighteen",
                                "nineteen", "twenty",
                                "thirty", "forty",
                                "fifty", "sixty",
                                "seventy", "eighty",
                                "ninety"};
                        static const uint64_t
                            kUnderValues[] = {
                                1, 2, 3, 4, 5, 6, 7, 8,
                                9, 10, 11, 12, 13, 14,
                                15, 16, 17, 18, 19, 20,
                                30, 40, 50, 60, 70, 80,
                                90};
                        for (size_t w = 0; w < 27;
                             ++w) {
                            const std::string word =
                                kUnder[w];
                            if (!match_word(pos,
                                            kUnder[w]))
                                continue;
                            const size_t after_at =
                                pos + word.size();
                            if (after_at >= end)
                                continue;
                            const char after =
                                value[after_at];
                            if (kUnderValues[w] >= 20 &&
                                (after == '-' ||
                                 after == ' ' ||
                                 after == '\t')) {
                                size_t ones_at =
                                    after_at;
                                if (after == '-') {
                                    ++ones_at;
                                } else {
                                    while (
                                        ones_at < end &&
                                        (value[ones_at] ==
                                             ' ' ||
                                         value[ones_at] ==
                                             '\t'))
                                        ++ones_at;
                                }
                                static const char* const
                                    kOnes[] = {
                                        "one", "two",
                                        "three", "four",
                                        "five", "six",
                                        "seven", "eight",
                                        "nine"};
                                for (size_t o = 0;
                                     o < 9; ++o) {
                                    const std::string
                                        ones = kOnes[o];
                                    if (!match_word(
                                            ones_at,
                                            kOnes[o]))
                                        continue;
                                    const size_t
                                        ones_end =
                                            ones_at +
                                            ones.size();
                                    if (ones_end < end &&
                                        (value[ones_end] ==
                                             ' ' ||
                                         value[ones_end] ==
                                             '\t' ||
                                         (hyphen_terminator &&
                                          value[ones_end] ==
                                              '-')))
                                        return {
                                            ones_end -
                                                pos,
                                            kUnderValues
                                                    [w] +
                                                o + 1};
                                }
                            }
                            if (after == ' ' ||
                                after == '\t' ||
                                (hyphen_terminator &&
                                 after == '-'))
                                return {word.size(),
                                        kUnderValues[w]};
                        }
                        return {0, 0};
                    };
                    const auto under_thousand_at =
                        [&value, end, &match_word,
                         &under_hundred_at](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        static const char* const
                            kMultipliers[] = {
                                "a", "an", "one", "two",
                                "three", "four", "five",
                                "six", "seven", "eight",
                                "nine"};
                        static const uint64_t
                            kMultiplierValues[] = {
                                1, 1, 1, 2, 3, 4, 5,
                                6, 7, 8, 9};
                        for (size_t m = 0; m < 11;
                             ++m) {
                            const std::string mult =
                                kMultipliers[m];
                            if (!match_word(
                                    at, kMultipliers[m]))
                                continue;
                            size_t hundred_at =
                                at + mult.size();
                            if (hundred_at >= end)
                                continue;
                            if (value[hundred_at] ==
                                '-') {
                                ++hundred_at;
                            } else if (
                                value[hundred_at] ==
                                    ' ' ||
                                value[hundred_at] ==
                                    '\t') {
                                while (
                                    hundred_at < end &&
                                    (value[hundred_at] ==
                                         ' ' ||
                                     value[hundred_at] ==
                                         '\t'))
                                    ++hundred_at;
                            } else {
                                continue;
                            }
                            if (!match_word(hundred_at,
                                            "hundred"))
                                continue;
                            const size_t hundred_end =
                                hundred_at + 7;
                            if (hundred_end >= end ||
                                (value[hundred_end] !=
                                     ' ' &&
                                 value[hundred_end] !=
                                     '\t' &&
                                 !(hyphen_terminator &&
                                   value[hundred_end] ==
                                       '-')))
                                continue;
                            size_t remainder_at =
                                hundred_end;
                            while (remainder_at < end &&
                                   (value[remainder_at] ==
                                        ' ' ||
                                    value[remainder_at] ==
                                        '\t'))
                                ++remainder_at;
                            size_t number_at =
                                remainder_at;
                            if (match_word(
                                    remainder_at, "and") &&
                                remainder_at + 3 < end &&
                                (value[remainder_at +
                                       3] == ' ' ||
                                 value[remainder_at +
                                       3] == '\t')) {
                                number_at =
                                    remainder_at + 3;
                                while (
                                    number_at < end &&
                                    (value[number_at] ==
                                         ' ' ||
                                     value[number_at] ==
                                         '\t'))
                                    ++number_at;
                            }
                            const auto remainder =
                                under_hundred_at(
                                    number_at,
                                    hyphen_terminator);
                            if (remainder.first > 0)
                                return {
                                    number_at - at +
                                        remainder.first,
                                    kMultiplierValues[m] *
                                            100 +
                                        remainder.second};
                            return {
                                hundred_end - at,
                                kMultiplierValues[m] *
                                    100};
                        }
                        return under_hundred_at(
                            at, hyphen_terminator);
                    };
                    const auto under_million_at =
                        [&value, end, &match_word,
                         &under_thousand_at](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.152: a thousand word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a thousand", "ninety
                        // thousand", "six hundred
                        // thousand") joined to
                        // "thousand" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // thousand five hundred",
                        // "one thousand and five").
                        // The whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "thousand", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the multiplier alone
                        // then fails on what follows
                        // it.
                        // A hyphen may terminate
                        // the multiplier only as
                        // the join to "thousand"
                        // ("one-thousand",
                        // "twenty-one-thousand");
                        // any other hyphen then
                        // fails at the unit.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t thousand_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (thousand_at < end &&
                                value[thousand_at] ==
                                    '-') {
                                ++thousand_at;
                                joined = true;
                            } else if (
                                thousand_at < end &&
                                (value[thousand_at] ==
                                     ' ' ||
                                 value[thousand_at] ==
                                     '\t')) {
                                while (
                                    thousand_at < end &&
                                    (value[thousand_at] ==
                                         ' ' ||
                                     value[thousand_at] ==
                                         '\t'))
                                    ++thousand_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(thousand_at,
                                           "thousand")) {
                                const size_t
                                    thousand_end =
                                        thousand_at + 8;
                                if (thousand_end <
                                        end &&
                                    (value[thousand_end] ==
                                         ' ' ||
                                     value[thousand_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[thousand_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        thousand_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_thousand_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0)
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            multiplier
                                                    .second *
                                                1000 +
                                                remainder
                                                    .second};
                                    return {
                                        thousand_end -
                                            at,
                                        multiplier.second *
                                            1000};
                                }
                            }
                            return multiplier;
                        }
                        return {0, 0};
                    };
                    const auto under_billion_at =
                        [&value, end, &match_word,
                         &under_million_at,
                         &under_thousand_at](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.153: a million word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a million", "ninety
                        // million", "six hundred
                        // million") joined to
                        // "million" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // million five hundred
                        // thousand", "one million
                        // and five"). The whole form
                        // must be followed by
                        // spaces/tabs (its unit). A
                        // bare "million", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the thousand form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "million"
                        // ("one-million",
                        // "twenty-one-million"); any
                        // other hyphen then fails
                        // at the unit.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t million_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (million_at < end &&
                                value[million_at] ==
                                    '-') {
                                ++million_at;
                                joined = true;
                            } else if (
                                million_at < end &&
                                (value[million_at] ==
                                     ' ' ||
                                 value[million_at] ==
                                     '\t')) {
                                while (
                                    million_at < end &&
                                    (value[million_at] ==
                                         ' ' ||
                                     value[million_at] ==
                                         '\t'))
                                    ++million_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(million_at,
                                           "million")) {
                                const size_t
                                    million_end =
                                        million_at + 7;
                                if (million_end <
                                        end &&
                                    (value[million_end] ==
                                         ' ' ||
                                     value[million_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[million_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        million_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_million_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0)
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            multiplier
                                                    .second *
                                                1000000 +
                                                remainder
                                                    .second};
                                    return {
                                        million_end -
                                            at,
                                        multiplier.second *
                                            1000000};
                                }
                            }
                            return under_million_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_trillion_at =
                        [&value, end, &match_word,
                         &under_billion_at,
                         &under_thousand_at](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.154: a billion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a billion", "ninety
                        // billion", "six hundred
                        // billion") joined to
                        // "billion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine million nine
                        // hundred ninety-nine
                        // thousand nine hundred
                        // ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // billion five hundred
                        // million", "one billion
                        // and five"). The whole form
                        // must be followed by
                        // spaces/tabs (its unit). A
                        // bare "billion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the million form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "billion"
                        // ("one-billion",
                        // "twenty-one-billion"); any
                        // other hyphen then fails
                        // at the unit.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t billion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (billion_at < end &&
                                value[billion_at] ==
                                    '-') {
                                ++billion_at;
                                joined = true;
                            } else if (
                                billion_at < end &&
                                (value[billion_at] ==
                                     ' ' ||
                                 value[billion_at] ==
                                     '\t')) {
                                while (
                                    billion_at < end &&
                                    (value[billion_at] ==
                                         ' ' ||
                                     value[billion_at] ==
                                         '\t'))
                                    ++billion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(billion_at,
                                           "billion")) {
                                const size_t
                                    billion_end =
                                        billion_at + 7;
                                if (billion_end <
                                        end &&
                                    (value[billion_end] ==
                                         ' ' ||
                                     value[billion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[billion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        billion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_billion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0)
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            multiplier
                                                    .second *
                                                1000000000 +
                                                remainder
                                                    .second};
                                    return {
                                        billion_end -
                                            at,
                                        multiplier.second *
                                            1000000000};
                                }
                            }
                            return under_billion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_quadrillion_at =
                        [&value, end, &match_word,
                         &under_trillion_at,
                         &under_thousand_at](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.155: a trillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a trillion", "ninety
                        // trillion", "six hundred
                        // trillion") joined to
                        // "trillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // trillion five hundred
                        // billion", "one trillion
                        // and five"). The whole form
                        // must be followed by
                        // spaces/tabs (its unit). A
                        // bare "trillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the billion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "trillion"
                        // ("one-trillion",
                        // "twenty-one-trillion"); any
                        // other hyphen then fails
                        // at the unit.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t trillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (trillion_at < end &&
                                value[trillion_at] ==
                                    '-') {
                                ++trillion_at;
                                joined = true;
                            } else if (
                                trillion_at < end &&
                                (value[trillion_at] ==
                                     ' ' ||
                                 value[trillion_at] ==
                                     '\t')) {
                                while (
                                    trillion_at < end &&
                                    (value[trillion_at] ==
                                         ' ' ||
                                     value[trillion_at] ==
                                         '\t'))
                                    ++trillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(trillion_at,
                                           "trillion")) {
                                const size_t
                                    trillion_end =
                                        trillion_at + 8;
                                if (trillion_end <
                                        end &&
                                    (value[trillion_end] ==
                                         ' ' ||
                                     value[trillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[trillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        trillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_trillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0)
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            multiplier
                                                    .second *
                                                1000000000000 +
                                                remainder
                                                    .second};
                                    return {
                                        trillion_end -
                                            at,
                                        multiplier.second *
                                            1000000000000};
                                }
                            }
                            return under_trillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_quintillion_at =
                        [&value, end, &match_word,
                         &under_quadrillion_at,
                         &under_thousand_at](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.156: a quadrillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a quadrillion", "ninety
                        // quadrillion", "six hundred
                        // quadrillion") joined to
                        // "quadrillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine trillion nine
                        // hundred ninety-nine billion
                        // nine hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // quadrillion five hundred
                        // trillion", "one quadrillion
                        // and five"). The whole form
                        // must be followed by
                        // spaces/tabs (its unit). A
                        // bare "quadrillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the trillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "quadrillion"
                        // ("one-quadrillion",
                        // "twenty-one-quadrillion"); any
                        // other hyphen then fails
                        // at the unit.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t quadrillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (quadrillion_at < end &&
                                value[quadrillion_at] ==
                                    '-') {
                                ++quadrillion_at;
                                joined = true;
                            } else if (
                                quadrillion_at < end &&
                                (value[quadrillion_at] ==
                                     ' ' ||
                                 value[quadrillion_at] ==
                                     '\t')) {
                                while (
                                    quadrillion_at < end &&
                                    (value[quadrillion_at] ==
                                         ' ' ||
                                     value[quadrillion_at] ==
                                         '\t'))
                                    ++quadrillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(quadrillion_at,
                                           "quadrillion")) {
                                const size_t
                                    quadrillion_end =
                                        quadrillion_at + 11;
                                if (quadrillion_end <
                                        end &&
                                    (value[quadrillion_end] ==
                                         ' ' ||
                                     value[quadrillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[quadrillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        quadrillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_quadrillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0)
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            multiplier
                                                    .second *
                                                1000000000000000 +
                                                remainder
                                                    .second};
                                    return {
                                        quadrillion_end -
                                            at,
                                        multiplier.second *
                                            1000000000000000};
                                }
                            }
                            return under_quadrillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_sextillion_at =
                        [&value, end, &match_word,
                         &under_quintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.157: a quintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a quintillion", "ninety
                        // quintillion", "six hundred
                        // quintillion") joined to
                        // "quintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine quadrillion nine
                        // hundred ninety-nine
                        // trillion nine hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // quintillion five hundred
                        // quadrillion", "one
                        // quintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "quintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the quadrillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "quintillion"
                        // ("one-quintillion",
                        // "twenty-one-quintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e20)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // eighteen digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t quintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (quintillion_at < end &&
                                value[quintillion_at] ==
                                    '-') {
                                ++quintillion_at;
                                joined = true;
                            } else if (
                                quintillion_at < end &&
                                (value[quintillion_at] ==
                                     ' ' ||
                                 value[quintillion_at] ==
                                     '\t')) {
                                while (
                                    quintillion_at < end &&
                                    (value[quintillion_at] ==
                                         ' ' ||
                                     value[quintillion_at] ==
                                         '\t'))
                                    ++quintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(quintillion_at,
                                           "quintillion")) {
                                const size_t
                                    quintillion_end =
                                        quintillion_at + 11;
                                if (quintillion_end <
                                        end &&
                                    (value[quintillion_end] ==
                                         ' ' ||
                                     value[quintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[quintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        quintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_quintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                std::to_string(
                                                    remainder
                                                        .second);
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                18 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(18,
                                                    '0');
                                    return {
                                        quintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_quintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_septillion_at =
                        [&value, end, &match_word,
                         &under_sextillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.158: a sextillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a sextillion", "ninety
                        // sextillion", "six hundred
                        // sextillion") joined to
                        // "sextillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine quintillion nine
                        // hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // sextillion five hundred
                        // quintillion", "one
                        // sextillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "sextillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the quintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "sextillion"
                        // ("one-sextillion",
                        // "twenty-one-sextillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e23)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // twenty-one digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t sextillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (sextillion_at < end &&
                                value[sextillion_at] ==
                                    '-') {
                                ++sextillion_at;
                                joined = true;
                            } else if (
                                sextillion_at < end &&
                                (value[sextillion_at] ==
                                     ' ' ||
                                 value[sextillion_at] ==
                                     '\t')) {
                                while (
                                    sextillion_at < end &&
                                    (value[sextillion_at] ==
                                         ' ' ||
                                     value[sextillion_at] ==
                                         '\t'))
                                    ++sextillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(sextillion_at,
                                           "sextillion")) {
                                const size_t
                                    sextillion_end =
                                        sextillion_at + 10;
                                if (sextillion_end <
                                        end &&
                                    (value[sextillion_end] ==
                                         ' ' ||
                                     value[sextillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[sextillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        sextillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_sextillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                21 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(21,
                                                    '0');
                                    return {
                                        sextillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_sextillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_octillion_at =
                        [&value, end, &match_word,
                         &under_septillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.159: a septillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a septillion", "ninety
                        // septillion", "six hundred
                        // septillion") joined to
                        // "septillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine sextillion nine
                        // hundred ninety-nine
                        // quintillion nine hundred
                        // ninety-nine quadrillion
                        // nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // septillion five hundred
                        // sextillion", "one
                        // septillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "septillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the sextillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "septillion"
                        // ("one-septillion",
                        // "twenty-one-septillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e26)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // twenty-four digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t septillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (septillion_at < end &&
                                value[septillion_at] ==
                                    '-') {
                                ++septillion_at;
                                joined = true;
                            } else if (
                                septillion_at < end &&
                                (value[septillion_at] ==
                                     ' ' ||
                                 value[septillion_at] ==
                                     '\t')) {
                                while (
                                    septillion_at < end &&
                                    (value[septillion_at] ==
                                         ' ' ||
                                     value[septillion_at] ==
                                         '\t'))
                                    ++septillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(septillion_at,
                                           "septillion")) {
                                const size_t
                                    septillion_end =
                                        septillion_at + 10;
                                if (septillion_end <
                                        end &&
                                    (value[septillion_end] ==
                                         ' ' ||
                                     value[septillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[septillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        septillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_septillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                24 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(24,
                                                    '0');
                                    return {
                                        septillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_septillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_nonillion_at =
                        [&value, end, &match_word,
                         &under_octillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.160: an octillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a octillion", "ninety
                        // octillion", "six hundred
                        // octillion") joined to
                        // "octillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine septillion nine
                        // hundred ninety-nine
                        // sextillion nine hundred
                        // ninety-nine quintillion
                        // nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // octillion five hundred
                        // septillion", "one
                        // octillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "octillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the septillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "octillion"
                        // ("one-octillion",
                        // "twenty-one-octillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e29)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // twenty-seven digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t octillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (octillion_at < end &&
                                value[octillion_at] ==
                                    '-') {
                                ++octillion_at;
                                joined = true;
                            } else if (
                                octillion_at < end &&
                                (value[octillion_at] ==
                                     ' ' ||
                                 value[octillion_at] ==
                                     '\t')) {
                                while (
                                    octillion_at < end &&
                                    (value[octillion_at] ==
                                         ' ' ||
                                     value[octillion_at] ==
                                         '\t'))
                                    ++octillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(octillion_at,
                                           "octillion")) {
                                const size_t
                                    octillion_end =
                                        octillion_at + 9;
                                if (octillion_end <
                                        end &&
                                    (value[octillion_end] ==
                                         ' ' ||
                                     value[octillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[octillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        octillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_octillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                27 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(27,
                                                    '0');
                                    return {
                                        octillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_octillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_decillion_at =
                        [&value, end, &match_word,
                         &under_nonillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.161: a nonillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a nonillion", "ninety
                        // nonillion", "six hundred
                        // nonillion") joined to
                        // "nonillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine octillion nine
                        // hundred ninety-nine
                        // septillion nine hundred
                        // ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred
                        // ninety-nine quadrillion
                        // nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // nonillion five hundred
                        // octillion", "one
                        // nonillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "nonillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the octillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "nonillion"
                        // ("one-nonillion",
                        // "twenty-one-nonillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e32)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // thirty digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t nonillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (nonillion_at < end &&
                                value[nonillion_at] ==
                                    '-') {
                                ++nonillion_at;
                                joined = true;
                            } else if (
                                nonillion_at < end &&
                                (value[nonillion_at] ==
                                     ' ' ||
                                 value[nonillion_at] ==
                                     '\t')) {
                                while (
                                    nonillion_at < end &&
                                    (value[nonillion_at] ==
                                         ' ' ||
                                     value[nonillion_at] ==
                                         '\t'))
                                    ++nonillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(nonillion_at,
                                           "nonillion")) {
                                const size_t
                                    nonillion_end =
                                        nonillion_at + 9;
                                if (nonillion_end <
                                        end &&
                                    (value[nonillion_end] ==
                                         ' ' ||
                                     value[nonillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[nonillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        nonillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_nonillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                30 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(30,
                                                    '0');
                                    return {
                                        nonillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_nonillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_undecillion_at =
                        [&value, end, &match_word,
                         &under_decillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.162: a decillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a decillion", "ninety
                        // decillion", "six hundred
                        // decillion") joined to
                        // "decillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine nonillion nine
                        // hundred ninety-nine
                        // octillion nine hundred
                        // ninety-nine septillion
                        // nine hundred ninety-nine
                        // sextillion nine hundred
                        // ninety-nine quintillion
                        // nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // decillion five hundred
                        // nonillion", "one
                        // decillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "decillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the nonillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "decillion"
                        // ("one-decillion",
                        // "twenty-one-decillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e35)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // thirty-three digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t decillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (decillion_at < end &&
                                value[decillion_at] ==
                                    '-') {
                                ++decillion_at;
                                joined = true;
                            } else if (
                                decillion_at < end &&
                                (value[decillion_at] ==
                                     ' ' ||
                                 value[decillion_at] ==
                                     '\t')) {
                                while (
                                    decillion_at < end &&
                                    (value[decillion_at] ==
                                         ' ' ||
                                     value[decillion_at] ==
                                         '\t'))
                                    ++decillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(decillion_at,
                                           "decillion")) {
                                const size_t
                                    decillion_end =
                                        decillion_at + 9;
                                if (decillion_end <
                                        end &&
                                    (value[decillion_end] ==
                                         ' ' ||
                                     value[decillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[decillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        decillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_decillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                33 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(33,
                                                    '0');
                                    return {
                                        decillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_decillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_duodecillion_at =
                        [&value, end, &match_word,
                         &under_undecillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.163: an undecillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("an undecillion", "ninety
                        // undecillion", "six hundred
                        // undecillion") joined to
                        // "undecillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine decillion nine
                        // hundred ninety-nine
                        // nonillion nine hundred
                        // ninety-nine octillion
                        // nine hundred ninety-nine
                        // septillion nine hundred
                        // ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // undecillion five hundred
                        // decillion", "one
                        // undecillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "undecillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the decillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "undecillion"
                        // ("one-undecillion",
                        // "twenty-one-undecillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e38)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // thirty-six digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t undecillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (undecillion_at < end &&
                                value[undecillion_at] ==
                                    '-') {
                                ++undecillion_at;
                                joined = true;
                            } else if (
                                undecillion_at < end &&
                                (value[undecillion_at] ==
                                     ' ' ||
                                 value[undecillion_at] ==
                                     '\t')) {
                                while (
                                    undecillion_at < end &&
                                    (value[undecillion_at] ==
                                         ' ' ||
                                     value[undecillion_at] ==
                                         '\t'))
                                    ++undecillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(undecillion_at,
                                           "undecillion")) {
                                const size_t
                                    undecillion_end =
                                        undecillion_at + 11;
                                if (undecillion_end <
                                        end &&
                                    (value[undecillion_end] ==
                                         ' ' ||
                                     value[undecillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[undecillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        undecillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_undecillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                36 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(36,
                                                    '0');
                                    return {
                                        undecillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_undecillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_tredecillion_at =
                        [&value, end, &match_word,
                         &under_duodecillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.164: a duodecillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a duodecillion", "ninety
                        // duodecillion", "six hundred
                        // duodecillion") joined to
                        // "duodecillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine undecillion nine
                        // hundred ninety-nine
                        // decillion nine hundred
                        // ninety-nine nonillion
                        // nine hundred ninety-nine
                        // octillion nine hundred
                        // ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // duodecillion five hundred
                        // undecillion", "one
                        // duodecillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "duodecillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the undecillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "duodecillion"
                        // ("one-duodecillion",
                        // "twenty-one-duodecillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e41)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // thirty-nine digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t duodecillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (duodecillion_at < end &&
                                value[duodecillion_at] ==
                                    '-') {
                                ++duodecillion_at;
                                joined = true;
                            } else if (
                                duodecillion_at < end &&
                                (value[duodecillion_at] ==
                                     ' ' ||
                                 value[duodecillion_at] ==
                                     '\t')) {
                                while (
                                    duodecillion_at < end &&
                                    (value[duodecillion_at] ==
                                         ' ' ||
                                     value[duodecillion_at] ==
                                         '\t'))
                                    ++duodecillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(duodecillion_at,
                                           "duodecillion")) {
                                const size_t
                                    duodecillion_end =
                                        duodecillion_at + 12;
                                if (duodecillion_end <
                                        end &&
                                    (value[duodecillion_end] ==
                                         ' ' ||
                                     value[duodecillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[duodecillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        duodecillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_duodecillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                39 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(39,
                                                    '0');
                                    return {
                                        duodecillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_duodecillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_quattuordecillion_at =
                        [&value, end, &match_word,
                         &under_tredecillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.165: a tredecillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a tredecillion", "ninety
                        // tredecillion", "six hundred
                        // tredecillion") joined to
                        // "tredecillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine duodecillion nine
                        // hundred ninety-nine
                        // undecillion nine hundred
                        // ninety-nine decillion
                        // nine hundred ninety-nine
                        // nonillion nine hundred
                        // ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // tredecillion five hundred
                        // duodecillion", "one
                        // tredecillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "tredecillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the duodecillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "tredecillion"
                        // ("one-tredecillion",
                        // "twenty-one-tredecillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e44)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // forty-two digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t tredecillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (tredecillion_at < end &&
                                value[tredecillion_at] ==
                                    '-') {
                                ++tredecillion_at;
                                joined = true;
                            } else if (
                                tredecillion_at < end &&
                                (value[tredecillion_at] ==
                                     ' ' ||
                                 value[tredecillion_at] ==
                                     '\t')) {
                                while (
                                    tredecillion_at < end &&
                                    (value[tredecillion_at] ==
                                         ' ' ||
                                     value[tredecillion_at] ==
                                         '\t'))
                                    ++tredecillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(tredecillion_at,
                                           "tredecillion")) {
                                const size_t
                                    tredecillion_end =
                                        tredecillion_at + 12;
                                if (tredecillion_end <
                                        end &&
                                    (value[tredecillion_end] ==
                                         ' ' ||
                                     value[tredecillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[tredecillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        tredecillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_tredecillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                42 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(42,
                                                    '0');
                                    return {
                                        tredecillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_tredecillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_quindecillion_at =
                        [&value, end, &match_word,
                         &under_quattuordecillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.166: a quattuordecillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a quattuordecillion", "ninety
                        // quattuordecillion", "six hundred
                        // quattuordecillion") joined to
                        // "quattuordecillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine tredecillion nine
                        // hundred ninety-nine
                        // duodecillion nine hundred
                        // ninety-nine undecillion
                        // nine hundred ninety-nine
                        // decillion nine hundred
                        // ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // quattuordecillion five hundred
                        // tredecillion", "one
                        // quattuordecillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "quattuordecillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the tredecillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "quattuordecillion"
                        // ("one-quattuordecillion",
                        // "twenty-one-quattuordecillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e47)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // forty-five digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t quattuordecillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (quattuordecillion_at < end &&
                                value[quattuordecillion_at] ==
                                    '-') {
                                ++quattuordecillion_at;
                                joined = true;
                            } else if (
                                quattuordecillion_at < end &&
                                (value[quattuordecillion_at] ==
                                     ' ' ||
                                 value[quattuordecillion_at] ==
                                     '\t')) {
                                while (
                                    quattuordecillion_at < end &&
                                    (value[quattuordecillion_at] ==
                                         ' ' ||
                                     value[quattuordecillion_at] ==
                                         '\t'))
                                    ++quattuordecillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(quattuordecillion_at,
                                           "quattuordecillion")) {
                                const size_t
                                    quattuordecillion_end =
                                        quattuordecillion_at + 17;
                                if (quattuordecillion_end <
                                        end &&
                                    (value[quattuordecillion_end] ==
                                         ' ' ||
                                     value[quattuordecillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[quattuordecillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        quattuordecillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_quattuordecillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                45 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(45,
                                                    '0');
                                    return {
                                        quattuordecillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_quattuordecillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_sexdecillion_at =
                        [&value, end, &match_word,
                         &under_quindecillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.167: a quindecillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a quindecillion", "ninety
                        // quindecillion", "six hundred
                        // quindecillion") joined to
                        // "quindecillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine quattuordecillion nine
                        // hundred ninety-nine
                        // tredecillion nine hundred
                        // ninety-nine duodecillion
                        // nine hundred ninety-nine
                        // undecillion nine hundred
                        // ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // quindecillion five hundred
                        // quattuordecillion", "one
                        // quindecillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "quindecillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the quattuordecillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "quindecillion"
                        // ("one-quindecillion",
                        // "twenty-one-quindecillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e50)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // forty-eight digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t quindecillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (quindecillion_at < end &&
                                value[quindecillion_at] ==
                                    '-') {
                                ++quindecillion_at;
                                joined = true;
                            } else if (
                                quindecillion_at < end &&
                                (value[quindecillion_at] ==
                                     ' ' ||
                                 value[quindecillion_at] ==
                                     '\t')) {
                                while (
                                    quindecillion_at < end &&
                                    (value[quindecillion_at] ==
                                         ' ' ||
                                     value[quindecillion_at] ==
                                         '\t'))
                                    ++quindecillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(quindecillion_at,
                                           "quindecillion")) {
                                const size_t
                                    quindecillion_end =
                                        quindecillion_at + 13;
                                if (quindecillion_end <
                                        end &&
                                    (value[quindecillion_end] ==
                                         ' ' ||
                                     value[quindecillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[quindecillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        quindecillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_quindecillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                48 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(48,
                                                    '0');
                                    return {
                                        quindecillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_quindecillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_septendecillion_at =
                        [&value, end, &match_word,
                         &under_sexdecillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.168: a sexdecillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a sexdecillion", "ninety
                        // sexdecillion", "six hundred
                        // sexdecillion") joined to
                        // "sexdecillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine quindecillion nine
                        // hundred ninety-nine
                        // quattuordecillion nine hundred
                        // ninety-nine tredecillion
                        // nine hundred ninety-nine
                        // duodecillion nine hundred
                        // ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // sexdecillion five hundred
                        // quindecillion", "one
                        // sexdecillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "sexdecillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the quindecillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "sexdecillion"
                        // ("one-sexdecillion",
                        // "twenty-one-sexdecillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e53)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // fifty-one digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t sexdecillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (sexdecillion_at < end &&
                                value[sexdecillion_at] ==
                                    '-') {
                                ++sexdecillion_at;
                                joined = true;
                            } else if (
                                sexdecillion_at < end &&
                                (value[sexdecillion_at] ==
                                     ' ' ||
                                 value[sexdecillion_at] ==
                                     '\t')) {
                                while (
                                    sexdecillion_at < end &&
                                    (value[sexdecillion_at] ==
                                         ' ' ||
                                     value[sexdecillion_at] ==
                                         '\t'))
                                    ++sexdecillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(sexdecillion_at,
                                           "sexdecillion")) {
                                const size_t
                                    sexdecillion_end =
                                        sexdecillion_at + 12;
                                if (sexdecillion_end <
                                        end &&
                                    (value[sexdecillion_end] ==
                                         ' ' ||
                                     value[sexdecillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[sexdecillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        sexdecillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_sexdecillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                51 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(51,
                                                    '0');
                                    return {
                                        sexdecillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_sexdecillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_octodecillion_at =
                        [&value, end, &match_word,
                         &under_septendecillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.169: a septendecillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a septendecillion", "ninety
                        // septendecillion", "six hundred
                        // septendecillion") joined to
                        // "septendecillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine sexdecillion nine
                        // hundred ninety-nine
                        // quindecillion nine hundred
                        // ninety-nine quattuordecillion
                        // nine hundred ninety-nine
                        // tredecillion nine hundred
                        // ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // septendecillion five hundred
                        // sexdecillion", "one
                        // septendecillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "septendecillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the sexdecillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "septendecillion"
                        // ("one-septendecillion",
                        // "twenty-one-septendecillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e56)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // fifty-four digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t septendecillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (septendecillion_at < end &&
                                value[septendecillion_at] ==
                                    '-') {
                                ++septendecillion_at;
                                joined = true;
                            } else if (
                                septendecillion_at < end &&
                                (value[septendecillion_at] ==
                                     ' ' ||
                                 value[septendecillion_at] ==
                                     '\t')) {
                                while (
                                    septendecillion_at < end &&
                                    (value[septendecillion_at] ==
                                         ' ' ||
                                     value[septendecillion_at] ==
                                         '\t'))
                                    ++septendecillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(septendecillion_at,
                                           "septendecillion")) {
                                const size_t
                                    septendecillion_end =
                                        septendecillion_at + 15;
                                if (septendecillion_end <
                                        end &&
                                    (value[septendecillion_end] ==
                                         ' ' ||
                                     value[septendecillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[septendecillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        septendecillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_septendecillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                54 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(54,
                                                    '0');
                                    return {
                                        septendecillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_septendecillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_novemdecillion_at =
                        [&value, end, &match_word,
                         &under_octodecillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.170: a octodecillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a octodecillion", "ninety
                        // octodecillion", "six hundred
                        // octodecillion") joined to
                        // "octodecillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine septendecillion nine
                        // hundred ninety-nine
                        // sexdecillion nine hundred
                        // ninety-nine quindecillion
                        // nine hundred ninety-nine
                        // quattuordecillion nine hundred
                        // ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // octodecillion five hundred
                        // septendecillion", "one
                        // octodecillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "octodecillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the septendecillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "octodecillion"
                        // ("one-octodecillion",
                        // "twenty-one-octodecillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e59)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // fifty-seven digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t octodecillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (octodecillion_at < end &&
                                value[octodecillion_at] ==
                                    '-') {
                                ++octodecillion_at;
                                joined = true;
                            } else if (
                                octodecillion_at < end &&
                                (value[octodecillion_at] ==
                                     ' ' ||
                                 value[octodecillion_at] ==
                                     '\t')) {
                                while (
                                    octodecillion_at < end &&
                                    (value[octodecillion_at] ==
                                         ' ' ||
                                     value[octodecillion_at] ==
                                         '\t'))
                                    ++octodecillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(octodecillion_at,
                                           "octodecillion")) {
                                const size_t
                                    octodecillion_end =
                                        octodecillion_at + 13;
                                if (octodecillion_end <
                                        end &&
                                    (value[octodecillion_end] ==
                                         ' ' ||
                                     value[octodecillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[octodecillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        octodecillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_octodecillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                57 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(57,
                                                    '0');
                                    return {
                                        octodecillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_octodecillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_vigintillion_at =
                        [&value, end, &match_word,
                         &under_novemdecillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.171: a novemdecillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a novemdecillion", "ninety
                        // novemdecillion", "six hundred
                        // novemdecillion") joined to
                        // "novemdecillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine octodecillion nine
                        // hundred ninety-nine
                        // septendecillion nine hundred
                        // ninety-nine sexdecillion
                        // nine hundred ninety-nine
                        // quindecillion nine hundred
                        // ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // novemdecillion five hundred
                        // octodecillion", "one
                        // novemdecillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "novemdecillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the octodecillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "novemdecillion"
                        // ("one-novemdecillion",
                        // "twenty-one-novemdecillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e62)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // sixty digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t novemdecillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (novemdecillion_at < end &&
                                value[novemdecillion_at] ==
                                    '-') {
                                ++novemdecillion_at;
                                joined = true;
                            } else if (
                                novemdecillion_at < end &&
                                (value[novemdecillion_at] ==
                                     ' ' ||
                                 value[novemdecillion_at] ==
                                     '\t')) {
                                while (
                                    novemdecillion_at < end &&
                                    (value[novemdecillion_at] ==
                                         ' ' ||
                                     value[novemdecillion_at] ==
                                         '\t'))
                                    ++novemdecillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(novemdecillion_at,
                                           "novemdecillion")) {
                                const size_t
                                    novemdecillion_end =
                                        novemdecillion_at + 14;
                                if (novemdecillion_end <
                                        end &&
                                    (value[novemdecillion_end] ==
                                         ' ' ||
                                     value[novemdecillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[novemdecillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        novemdecillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_novemdecillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                60 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(60,
                                                    '0');
                                    return {
                                        novemdecillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_novemdecillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_unvigintillion_at =
                        [&value, end, &match_word,
                         &under_vigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.172: a vigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a vigintillion", "ninety
                        // vigintillion", "six hundred
                        // vigintillion") joined to
                        // "vigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine novemdecillion nine
                        // hundred ninety-nine
                        // octodecillion nine hundred
                        // ninety-nine septendecillion
                        // nine hundred ninety-nine
                        // sexdecillion nine hundred
                        // ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // vigintillion five hundred
                        // novemdecillion", "one
                        // vigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "vigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the novemdecillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "vigintillion"
                        // ("one-vigintillion",
                        // "twenty-one-vigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e65)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // sixty-three digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t vigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (vigintillion_at < end &&
                                value[vigintillion_at] ==
                                    '-') {
                                ++vigintillion_at;
                                joined = true;
                            } else if (
                                vigintillion_at < end &&
                                (value[vigintillion_at] ==
                                     ' ' ||
                                 value[vigintillion_at] ==
                                     '\t')) {
                                while (
                                    vigintillion_at < end &&
                                    (value[vigintillion_at] ==
                                         ' ' ||
                                     value[vigintillion_at] ==
                                         '\t'))
                                    ++vigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(vigintillion_at,
                                           "vigintillion")) {
                                const size_t
                                    vigintillion_end =
                                        vigintillion_at + 12;
                                if (vigintillion_end <
                                        end &&
                                    (value[vigintillion_end] ==
                                         ' ' ||
                                     value[vigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[vigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        vigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_vigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                63 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(63,
                                                    '0');
                                    return {
                                        vigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_vigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_duovigintillion_at =
                        [&value, end, &match_word,
                         &under_unvigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.173: a unvigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a unvigintillion", "ninety
                        // unvigintillion", "six hundred
                        // unvigintillion") joined to
                        // "unvigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine vigintillion nine
                        // hundred ninety-nine
                        // novemdecillion nine hundred
                        // ninety-nine octodecillion
                        // nine hundred ninety-nine
                        // septendecillion nine hundred
                        // ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // unvigintillion five hundred
                        // vigintillion", "one
                        // unvigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "unvigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the vigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "unvigintillion"
                        // ("one-unvigintillion",
                        // "twenty-one-unvigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e68)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // sixty-six digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t unvigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (unvigintillion_at < end &&
                                value[unvigintillion_at] ==
                                    '-') {
                                ++unvigintillion_at;
                                joined = true;
                            } else if (
                                unvigintillion_at < end &&
                                (value[unvigintillion_at] ==
                                     ' ' ||
                                 value[unvigintillion_at] ==
                                     '\t')) {
                                while (
                                    unvigintillion_at < end &&
                                    (value[unvigintillion_at] ==
                                         ' ' ||
                                     value[unvigintillion_at] ==
                                         '\t'))
                                    ++unvigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(unvigintillion_at,
                                           "unvigintillion")) {
                                const size_t
                                    unvigintillion_end =
                                        unvigintillion_at + 14;
                                if (unvigintillion_end <
                                        end &&
                                    (value[unvigintillion_end] ==
                                         ' ' ||
                                     value[unvigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[unvigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        unvigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_unvigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                66 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(66,
                                                    '0');
                                    return {
                                        unvigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_unvigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_trevigintillion_at =
                        [&value, end, &match_word,
                         &under_duovigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.174: a duovigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a duovigintillion", "ninety
                        // duovigintillion", "six hundred
                        // duovigintillion") joined to
                        // "duovigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine unvigintillion nine
                        // hundred ninety-nine
                        // vigintillion nine hundred
                        // ninety-nine novemdecillion
                        // nine hundred ninety-nine
                        // octodecillion nine hundred
                        // ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // duovigintillion five hundred
                        // unvigintillion", "one
                        // duovigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "duovigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the unvigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "duovigintillion"
                        // ("one-duovigintillion",
                        // "twenty-one-duovigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e71)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // sixty-nine digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t duovigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (duovigintillion_at < end &&
                                value[duovigintillion_at] ==
                                    '-') {
                                ++duovigintillion_at;
                                joined = true;
                            } else if (
                                duovigintillion_at < end &&
                                (value[duovigintillion_at] ==
                                     ' ' ||
                                 value[duovigintillion_at] ==
                                     '\t')) {
                                while (
                                    duovigintillion_at < end &&
                                    (value[duovigintillion_at] ==
                                         ' ' ||
                                     value[duovigintillion_at] ==
                                         '\t'))
                                    ++duovigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(duovigintillion_at,
                                           "duovigintillion")) {
                                const size_t
                                    duovigintillion_end =
                                        duovigintillion_at + 15;
                                if (duovigintillion_end <
                                        end &&
                                    (value[duovigintillion_end] ==
                                         ' ' ||
                                     value[duovigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[duovigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        duovigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_duovigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                69 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(69,
                                                    '0');
                                    return {
                                        duovigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_duovigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_quattuorvigintillion_at =
                        [&value, end, &match_word,
                         &under_trevigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.175: a trevigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a trevigintillion", "ninety
                        // trevigintillion", "six hundred
                        // trevigintillion") joined to
                        // "trevigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine duovigintillion nine
                        // hundred ninety-nine
                        // unvigintillion nine hundred
                        // ninety-nine vigintillion
                        // nine hundred ninety-nine
                        // novemdecillion nine hundred
                        // ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // trevigintillion five hundred
                        // duovigintillion", "one
                        // trevigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "trevigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the duovigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "trevigintillion"
                        // ("one-trevigintillion",
                        // "twenty-one-trevigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e74)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // seventy-two digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t trevigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (trevigintillion_at < end &&
                                value[trevigintillion_at] ==
                                    '-') {
                                ++trevigintillion_at;
                                joined = true;
                            } else if (
                                trevigintillion_at < end &&
                                (value[trevigintillion_at] ==
                                     ' ' ||
                                 value[trevigintillion_at] ==
                                     '\t')) {
                                while (
                                    trevigintillion_at < end &&
                                    (value[trevigintillion_at] ==
                                         ' ' ||
                                     value[trevigintillion_at] ==
                                         '\t'))
                                    ++trevigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(trevigintillion_at,
                                           "trevigintillion")) {
                                const size_t
                                    trevigintillion_end =
                                        trevigintillion_at + 15;
                                if (trevigintillion_end <
                                        end &&
                                    (value[trevigintillion_end] ==
                                         ' ' ||
                                     value[trevigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[trevigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        trevigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_trevigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                72 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(72,
                                                    '0');
                                    return {
                                        trevigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_trevigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_quinquavigintillion_at =
                        [&value, end, &match_word,
                         &under_quattuorvigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.176: a quattuorvigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a quattuorvigintillion", "ninety
                        // quattuorvigintillion", "six hundred
                        // quattuorvigintillion") joined to
                        // "quattuorvigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine trevigintillion nine
                        // hundred ninety-nine
                        // duovigintillion nine hundred
                        // ninety-nine unvigintillion
                        // nine hundred ninety-nine
                        // vigintillion nine hundred
                        // ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // quattuorvigintillion five hundred
                        // trevigintillion", "one
                        // quattuorvigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "quattuorvigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the trevigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "quattuorvigintillion"
                        // ("one-quattuorvigintillion",
                        // "twenty-one-quattuorvigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e77)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // seventy-five digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t quattuorvigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (quattuorvigintillion_at < end &&
                                value[quattuorvigintillion_at] ==
                                    '-') {
                                ++quattuorvigintillion_at;
                                joined = true;
                            } else if (
                                quattuorvigintillion_at < end &&
                                (value[quattuorvigintillion_at] ==
                                     ' ' ||
                                 value[quattuorvigintillion_at] ==
                                     '\t')) {
                                while (
                                    quattuorvigintillion_at < end &&
                                    (value[quattuorvigintillion_at] ==
                                         ' ' ||
                                     value[quattuorvigintillion_at] ==
                                         '\t'))
                                    ++quattuorvigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(quattuorvigintillion_at,
                                           "quattuorvigintillion")) {
                                const size_t
                                    quattuorvigintillion_end =
                                        quattuorvigintillion_at + 20;
                                if (quattuorvigintillion_end <
                                        end &&
                                    (value[quattuorvigintillion_end] ==
                                         ' ' ||
                                     value[quattuorvigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[quattuorvigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        quattuorvigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_quattuorvigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                75 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(75,
                                                    '0');
                                    return {
                                        quattuorvigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_quattuorvigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_sexvigintillion_at =
                        [&value, end, &match_word,
                         &under_quinquavigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.177: a quinquavigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a quinquavigintillion", "ninety
                        // quinquavigintillion", "six hundred
                        // quinquavigintillion") joined to
                        // "quinquavigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine quattuorvigintillion nine
                        // hundred ninety-nine
                        // trevigintillion nine hundred
                        // ninety-nine duovigintillion
                        // nine hundred ninety-nine
                        // unvigintillion nine hundred
                        // ninety-nine vigintillion nine
                        // hundred ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // quinquavigintillion five hundred
                        // quattuorvigintillion", "one
                        // quinquavigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "quinquavigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the quattuorvigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "quinquavigintillion"
                        // ("one-quinquavigintillion",
                        // "twenty-one-quinquavigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e80)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // seventy-eight digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t quinquavigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (quinquavigintillion_at < end &&
                                value[quinquavigintillion_at] ==
                                    '-') {
                                ++quinquavigintillion_at;
                                joined = true;
                            } else if (
                                quinquavigintillion_at < end &&
                                (value[quinquavigintillion_at] ==
                                     ' ' ||
                                 value[quinquavigintillion_at] ==
                                     '\t')) {
                                while (
                                    quinquavigintillion_at < end &&
                                    (value[quinquavigintillion_at] ==
                                         ' ' ||
                                     value[quinquavigintillion_at] ==
                                         '\t'))
                                    ++quinquavigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(quinquavigintillion_at,
                                           "quinquavigintillion")) {
                                const size_t
                                    quinquavigintillion_end =
                                        quinquavigintillion_at + 19;
                                if (quinquavigintillion_end <
                                        end &&
                                    (value[quinquavigintillion_end] ==
                                         ' ' ||
                                     value[quinquavigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[quinquavigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        quinquavigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_quinquavigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                78 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(78,
                                                    '0');
                                    return {
                                        quinquavigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_quinquavigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_septenvigintillion_at =
                        [&value, end, &match_word,
                         &under_sexvigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.178: a sexvigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a sexvigintillion", "ninety
                        // sexvigintillion", "six hundred
                        // sexvigintillion") joined to
                        // "sexvigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine quinquavigintillion nine
                        // hundred ninety-nine
                        // quattuorvigintillion nine hundred
                        // ninety-nine trevigintillion
                        // nine hundred ninety-nine
                        // duovigintillion nine hundred
                        // ninety-nine unvigintillion nine
                        // hundred ninety-nine vigintillion nine
                        // hundred ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // sexvigintillion five hundred
                        // quinquavigintillion", "one
                        // sexvigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "sexvigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the quinquavigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "sexvigintillion"
                        // ("one-sexvigintillion",
                        // "twenty-one-sexvigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e83)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // eighty-one digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t sexvigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (sexvigintillion_at < end &&
                                value[sexvigintillion_at] ==
                                    '-') {
                                ++sexvigintillion_at;
                                joined = true;
                            } else if (
                                sexvigintillion_at < end &&
                                (value[sexvigintillion_at] ==
                                     ' ' ||
                                 value[sexvigintillion_at] ==
                                     '\t')) {
                                while (
                                    sexvigintillion_at < end &&
                                    (value[sexvigintillion_at] ==
                                         ' ' ||
                                     value[sexvigintillion_at] ==
                                         '\t'))
                                    ++sexvigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(sexvigintillion_at,
                                           "sexvigintillion")) {
                                const size_t
                                    sexvigintillion_end =
                                        sexvigintillion_at + 15;
                                if (sexvigintillion_end <
                                        end &&
                                    (value[sexvigintillion_end] ==
                                         ' ' ||
                                     value[sexvigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[sexvigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        sexvigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_sexvigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                81 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(81,
                                                    '0');
                                    return {
                                        sexvigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_sexvigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_octovigintillion_at =
                        [&value, end, &match_word,
                         &under_septenvigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.179: a septenvigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a septenvigintillion", "ninety
                        // septenvigintillion", "six hundred
                        // septenvigintillion") joined to
                        // "septenvigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine sexvigintillion nine
                        // hundred ninety-nine
                        // quinquavigintillion nine hundred
                        // ninety-nine quattuorvigintillion
                        // nine hundred ninety-nine
                        // trevigintillion nine hundred
                        // ninety-nine duovigintillion nine
                        // hundred ninety-nine unvigintillion nine
                        // hundred ninety-nine vigintillion nine
                        // hundred ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // septenvigintillion five hundred
                        // sexvigintillion", "one
                        // septenvigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "septenvigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the sexvigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "septenvigintillion"
                        // ("one-septenvigintillion",
                        // "twenty-one-septenvigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e86)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // eighty-four digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t septenvigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (septenvigintillion_at < end &&
                                value[septenvigintillion_at] ==
                                    '-') {
                                ++septenvigintillion_at;
                                joined = true;
                            } else if (
                                septenvigintillion_at < end &&
                                (value[septenvigintillion_at] ==
                                     ' ' ||
                                 value[septenvigintillion_at] ==
                                     '\t')) {
                                while (
                                    septenvigintillion_at < end &&
                                    (value[septenvigintillion_at] ==
                                         ' ' ||
                                     value[septenvigintillion_at] ==
                                         '\t'))
                                    ++septenvigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(septenvigintillion_at,
                                           "septenvigintillion")) {
                                const size_t
                                    septenvigintillion_end =
                                        septenvigintillion_at + 18;
                                if (septenvigintillion_end <
                                        end &&
                                    (value[septenvigintillion_end] ==
                                         ' ' ||
                                     value[septenvigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[septenvigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        septenvigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_septenvigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                84 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(84,
                                                    '0');
                                    return {
                                        septenvigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_septenvigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_novemvigintillion_at =
                        [&value, end, &match_word,
                         &under_octovigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.180: a octovigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a octovigintillion", "ninety
                        // octovigintillion", "six hundred
                        // octovigintillion") joined to
                        // "octovigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine septenvigintillion nine
                        // hundred ninety-nine
                        // sexvigintillion nine hundred
                        // ninety-nine quinquavigintillion
                        // nine hundred ninety-nine
                        // quattuorvigintillion nine hundred
                        // ninety-nine trevigintillion nine
                        // hundred ninety-nine duovigintillion nine
                        // hundred ninety-nine unvigintillion nine
                        // hundred ninety-nine vigintillion nine
                        // hundred ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // octovigintillion five hundred
                        // septenvigintillion", "one
                        // octovigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "octovigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the septenvigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "octovigintillion"
                        // ("one-octovigintillion",
                        // "twenty-one-octovigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e89)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // eighty-seven digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t octovigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (octovigintillion_at < end &&
                                value[octovigintillion_at] ==
                                    '-') {
                                ++octovigintillion_at;
                                joined = true;
                            } else if (
                                octovigintillion_at < end &&
                                (value[octovigintillion_at] ==
                                     ' ' ||
                                 value[octovigintillion_at] ==
                                     '\t')) {
                                while (
                                    octovigintillion_at < end &&
                                    (value[octovigintillion_at] ==
                                         ' ' ||
                                     value[octovigintillion_at] ==
                                         '\t'))
                                    ++octovigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(octovigintillion_at,
                                           "octovigintillion")) {
                                const size_t
                                    octovigintillion_end =
                                        octovigintillion_at + 16;
                                if (octovigintillion_end <
                                        end &&
                                    (value[octovigintillion_end] ==
                                         ' ' ||
                                     value[octovigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[octovigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        octovigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_octovigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                87 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(87,
                                                    '0');
                                    return {
                                        octovigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_octovigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_trigintillion_at =
                        [&value, end, &match_word,
                         &under_novemvigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.181: a novemvigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a novemvigintillion", "ninety
                        // novemvigintillion", "six hundred
                        // novemvigintillion") joined to
                        // "novemvigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine octovigintillion nine
                        // hundred ninety-nine
                        // septenvigintillion nine hundred
                        // ninety-nine sexvigintillion
                        // nine hundred ninety-nine
                        // quinquavigintillion nine hundred
                        // ninety-nine quattuorvigintillion nine
                        // hundred ninety-nine trevigintillion nine
                        // hundred ninety-nine duovigintillion nine
                        // hundred ninety-nine unvigintillion nine
                        // hundred ninety-nine vigintillion nine
                        // hundred ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // novemvigintillion five hundred
                        // octovigintillion", "one
                        // novemvigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "novemvigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the octovigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "novemvigintillion"
                        // ("one-novemvigintillion",
                        // "twenty-one-novemvigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e92)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // ninety digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t novemvigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (novemvigintillion_at < end &&
                                value[novemvigintillion_at] ==
                                    '-') {
                                ++novemvigintillion_at;
                                joined = true;
                            } else if (
                                novemvigintillion_at < end &&
                                (value[novemvigintillion_at] ==
                                     ' ' ||
                                 value[novemvigintillion_at] ==
                                     '\t')) {
                                while (
                                    novemvigintillion_at < end &&
                                    (value[novemvigintillion_at] ==
                                         ' ' ||
                                     value[novemvigintillion_at] ==
                                         '\t'))
                                    ++novemvigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(novemvigintillion_at,
                                           "novemvigintillion")) {
                                const size_t
                                    novemvigintillion_end =
                                        novemvigintillion_at + 17;
                                if (novemvigintillion_end <
                                        end &&
                                    (value[novemvigintillion_end] ==
                                         ' ' ||
                                     value[novemvigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[novemvigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        novemvigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_novemvigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                90 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(90,
                                                    '0');
                                    return {
                                        novemvigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_novemvigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_untrigintillion_at =
                        [&value, end, &match_word,
                         &under_trigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.182: a trigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a trigintillion", "ninety
                        // trigintillion", "six hundred
                        // trigintillion") joined to
                        // "trigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine novemvigintillion nine
                        // hundred ninety-nine
                        // octovigintillion nine hundred
                        // ninety-nine septenvigintillion
                        // nine hundred ninety-nine
                        // sexvigintillion nine hundred
                        // ninety-nine quinquavigintillion nine
                        // hundred ninety-nine quattuorvigintillion nine
                        // hundred ninety-nine trevigintillion nine
                        // hundred ninety-nine duovigintillion nine
                        // hundred ninety-nine unvigintillion nine
                        // hundred ninety-nine vigintillion nine
                        // hundred ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // trigintillion five hundred
                        // novemvigintillion", "one
                        // trigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "trigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the novemvigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "trigintillion"
                        // ("one-trigintillion",
                        // "twenty-one-trigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e95)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // ninety-three digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t trigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (trigintillion_at < end &&
                                value[trigintillion_at] ==
                                    '-') {
                                ++trigintillion_at;
                                joined = true;
                            } else if (
                                trigintillion_at < end &&
                                (value[trigintillion_at] ==
                                     ' ' ||
                                 value[trigintillion_at] ==
                                     '\t')) {
                                while (
                                    trigintillion_at < end &&
                                    (value[trigintillion_at] ==
                                         ' ' ||
                                     value[trigintillion_at] ==
                                         '\t'))
                                    ++trigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(trigintillion_at,
                                           "trigintillion")) {
                                const size_t
                                    trigintillion_end =
                                        trigintillion_at + 13;
                                if (trigintillion_end <
                                        end &&
                                    (value[trigintillion_end] ==
                                         ' ' ||
                                     value[trigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[trigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        trigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_trigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                93 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(93,
                                                    '0');
                                    return {
                                        trigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_trigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_duotrigintillion_at =
                        [&value, end, &match_word,
                         &under_untrigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.183: an untrigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("an untrigintillion", "ninety
                        // untrigintillion", "six hundred
                        // untrigintillion") joined to
                        // "untrigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine trigintillion nine
                        // hundred ninety-nine
                        // novemvigintillion nine hundred
                        // ninety-nine octovigintillion
                        // nine hundred ninety-nine
                        // septenvigintillion nine hundred
                        // ninety-nine sexvigintillion nine
                        // hundred ninety-nine quinquavigintillion nine
                        // hundred ninety-nine quattuorvigintillion nine
                        // hundred ninety-nine trevigintillion nine
                        // hundred ninety-nine duovigintillion nine
                        // hundred ninety-nine unvigintillion nine
                        // hundred ninety-nine vigintillion nine
                        // hundred ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // untrigintillion five hundred
                        // trigintillion", "one
                        // untrigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "untrigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the trigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "untrigintillion"
                        // ("one-untrigintillion",
                        // "twenty-one-untrigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e98)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // ninety-six digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t untrigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (untrigintillion_at < end &&
                                value[untrigintillion_at] ==
                                    '-') {
                                ++untrigintillion_at;
                                joined = true;
                            } else if (
                                untrigintillion_at < end &&
                                (value[untrigintillion_at] ==
                                     ' ' ||
                                 value[untrigintillion_at] ==
                                     '\t')) {
                                while (
                                    untrigintillion_at < end &&
                                    (value[untrigintillion_at] ==
                                         ' ' ||
                                     value[untrigintillion_at] ==
                                         '\t'))
                                    ++untrigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(untrigintillion_at,
                                           "untrigintillion")) {
                                const size_t
                                    untrigintillion_end =
                                        untrigintillion_at + 15;
                                if (untrigintillion_end <
                                        end &&
                                    (value[untrigintillion_end] ==
                                         ' ' ||
                                     value[untrigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[untrigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        untrigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_untrigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                96 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(96,
                                                    '0');
                                    return {
                                        untrigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_untrigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_tretrigintillion_at =
                        [&value, end, &match_word,
                         &under_duotrigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.184: a duotrigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a duotrigintillion", "ninety
                        // duotrigintillion", "six hundred
                        // duotrigintillion") joined to
                        // "duotrigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine untrigintillion nine
                        // hundred ninety-nine
                        // trigintillion nine hundred
                        // ninety-nine novemvigintillion
                        // nine hundred ninety-nine
                        // octovigintillion nine hundred
                        // ninety-nine septenvigintillion nine
                        // hundred ninety-nine sexvigintillion nine
                        // hundred ninety-nine quinquavigintillion nine
                        // hundred ninety-nine quattuorvigintillion nine
                        // hundred ninety-nine trevigintillion nine
                        // hundred ninety-nine duovigintillion nine
                        // hundred ninety-nine unvigintillion nine
                        // hundred ninety-nine vigintillion nine
                        // hundred ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // duotrigintillion five hundred
                        // untrigintillion", "one
                        // duotrigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "duotrigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the untrigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "duotrigintillion"
                        // ("one-duotrigintillion",
                        // "twenty-one-duotrigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e101)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // ninety-nine digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t duotrigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (duotrigintillion_at < end &&
                                value[duotrigintillion_at] ==
                                    '-') {
                                ++duotrigintillion_at;
                                joined = true;
                            } else if (
                                duotrigintillion_at < end &&
                                (value[duotrigintillion_at] ==
                                     ' ' ||
                                 value[duotrigintillion_at] ==
                                     '\t')) {
                                while (
                                    duotrigintillion_at < end &&
                                    (value[duotrigintillion_at] ==
                                         ' ' ||
                                     value[duotrigintillion_at] ==
                                         '\t'))
                                    ++duotrigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(duotrigintillion_at,
                                           "duotrigintillion")) {
                                const size_t
                                    duotrigintillion_end =
                                        duotrigintillion_at + 16;
                                if (duotrigintillion_end <
                                        end &&
                                    (value[duotrigintillion_end] ==
                                         ' ' ||
                                     value[duotrigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[duotrigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        duotrigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_duotrigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                99 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(99,
                                                    '0');
                                    return {
                                        duotrigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_duotrigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_quattuortrigintillion_at =
                        [&value, end, &match_word,
                         &under_tretrigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.185: a tretrigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a tretrigintillion", "ninety
                        // tretrigintillion", "six hundred
                        // tretrigintillion") joined to
                        // "tretrigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine duotrigintillion nine
                        // hundred ninety-nine
                        // untrigintillion nine hundred
                        // ninety-nine trigintillion
                        // nine hundred ninety-nine
                        // novemvigintillion nine hundred
                        // ninety-nine octovigintillion nine
                        // hundred ninety-nine septenvigintillion nine
                        // hundred ninety-nine sexvigintillion nine
                        // hundred ninety-nine quinquavigintillion nine
                        // hundred ninety-nine quattuorvigintillion nine
                        // hundred ninety-nine trevigintillion nine
                        // hundred ninety-nine duovigintillion nine
                        // hundred ninety-nine unvigintillion nine
                        // hundred ninety-nine vigintillion nine
                        // hundred ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // tretrigintillion five hundred
                        // duotrigintillion", "one
                        // tretrigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "tretrigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the duotrigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "tretrigintillion"
                        // ("one-tretrigintillion",
                        // "twenty-one-tretrigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e104)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // one hundred two digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t tretrigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (tretrigintillion_at < end &&
                                value[tretrigintillion_at] ==
                                    '-') {
                                ++tretrigintillion_at;
                                joined = true;
                            } else if (
                                tretrigintillion_at < end &&
                                (value[tretrigintillion_at] ==
                                     ' ' ||
                                 value[tretrigintillion_at] ==
                                     '\t')) {
                                while (
                                    tretrigintillion_at < end &&
                                    (value[tretrigintillion_at] ==
                                         ' ' ||
                                     value[tretrigintillion_at] ==
                                         '\t'))
                                    ++tretrigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(tretrigintillion_at,
                                           "tretrigintillion")) {
                                const size_t
                                    tretrigintillion_end =
                                        tretrigintillion_at + 16;
                                if (tretrigintillion_end <
                                        end &&
                                    (value[tretrigintillion_end] ==
                                         ' ' ||
                                     value[tretrigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[tretrigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        tretrigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_tretrigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                102 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(102,
                                                    '0');
                                    return {
                                        tretrigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_tretrigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_quinquetrigintillion_at =
                        [&value, end, &match_word,
                         &under_quattuortrigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.186: a quattuortrigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a quattuortrigintillion", "ninety
                        // quattuortrigintillion", "six hundred
                        // quattuortrigintillion") joined to
                        // "quattuortrigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine tretrigintillion nine
                        // hundred ninety-nine
                        // duotrigintillion nine hundred
                        // ninety-nine untrigintillion
                        // nine hundred ninety-nine
                        // trigintillion nine hundred
                        // ninety-nine novemvigintillion nine
                        // hundred ninety-nine octovigintillion nine
                        // hundred ninety-nine septenvigintillion nine
                        // hundred ninety-nine sexvigintillion nine
                        // hundred ninety-nine quinquavigintillion nine
                        // hundred ninety-nine quattuorvigintillion nine
                        // hundred ninety-nine trevigintillion nine
                        // hundred ninety-nine duovigintillion nine
                        // hundred ninety-nine unvigintillion nine
                        // hundred ninety-nine vigintillion nine
                        // hundred ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // quattuortrigintillion five hundred
                        // tretrigintillion", "one
                        // quattuortrigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "quattuortrigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the tretrigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "quattuortrigintillion"
                        // ("one-quattuortrigintillion",
                        // "twenty-one-quattuortrigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e107)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // one hundred five digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t quattuortrigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (quattuortrigintillion_at < end &&
                                value[quattuortrigintillion_at] ==
                                    '-') {
                                ++quattuortrigintillion_at;
                                joined = true;
                            } else if (
                                quattuortrigintillion_at < end &&
                                (value[quattuortrigintillion_at] ==
                                     ' ' ||
                                 value[quattuortrigintillion_at] ==
                                     '\t')) {
                                while (
                                    quattuortrigintillion_at < end &&
                                    (value[quattuortrigintillion_at] ==
                                         ' ' ||
                                     value[quattuortrigintillion_at] ==
                                         '\t'))
                                    ++quattuortrigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(quattuortrigintillion_at,
                                           "quattuortrigintillion")) {
                                const size_t
                                    quattuortrigintillion_end =
                                        quattuortrigintillion_at + 21;
                                if (quattuortrigintillion_end <
                                        end &&
                                    (value[quattuortrigintillion_end] ==
                                         ' ' ||
                                     value[quattuortrigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[quattuortrigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        quattuortrigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_quattuortrigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                105 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(105,
                                                    '0');
                                    return {
                                        quattuortrigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_quattuortrigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_sextrigintillion_at =
                        [&value, end, &match_word,
                         &under_quinquetrigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.187: a quinquetrigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a quinquetrigintillion", "ninety
                        // quinquetrigintillion", "six hundred
                        // quinquetrigintillion") joined to
                        // "quinquetrigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine quattuortrigintillion nine
                        // hundred ninety-nine
                        // tretrigintillion nine hundred
                        // ninety-nine duotrigintillion
                        // nine hundred ninety-nine
                        // untrigintillion nine hundred
                        // ninety-nine trigintillion nine
                        // hundred ninety-nine novemvigintillion nine
                        // hundred ninety-nine octovigintillion nine
                        // hundred ninety-nine septenvigintillion nine
                        // hundred ninety-nine sexvigintillion nine
                        // hundred ninety-nine quinquavigintillion nine
                        // hundred ninety-nine quattuorvigintillion nine
                        // hundred ninety-nine trevigintillion nine
                        // hundred ninety-nine ununvigintillion nine
                        // hundred ninety-nine unvigintillion nine
                        // hundred ninety-nine vigintillion nine
                        // hundred ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // quinquetrigintillion five hundred
                        // quattuortrigintillion", "one
                        // quinquetrigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "quinquetrigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the quattuortrigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "quinquetrigintillion"
                        // ("one-quinquetrigintillion",
                        // "twenty-one-quinquetrigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e110)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // one hundred eight digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t quinquetrigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (quinquetrigintillion_at < end &&
                                value[quinquetrigintillion_at] ==
                                    '-') {
                                ++quinquetrigintillion_at;
                                joined = true;
                            } else if (
                                quinquetrigintillion_at < end &&
                                (value[quinquetrigintillion_at] ==
                                     ' ' ||
                                 value[quinquetrigintillion_at] ==
                                     '\t')) {
                                while (
                                    quinquetrigintillion_at < end &&
                                    (value[quinquetrigintillion_at] ==
                                         ' ' ||
                                     value[quinquetrigintillion_at] ==
                                         '\t'))
                                    ++quinquetrigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(quinquetrigintillion_at,
                                           "quinquetrigintillion")) {
                                const size_t
                                    quinquetrigintillion_end =
                                        quinquetrigintillion_at + 20;
                                if (quinquetrigintillion_end <
                                        end &&
                                    (value[quinquetrigintillion_end] ==
                                         ' ' ||
                                     value[quinquetrigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[quinquetrigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        quinquetrigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_quinquetrigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                108 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(108,
                                                    '0');
                                    return {
                                        quinquetrigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_quinquetrigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_septentrigintillion_at =
                        [&value, end, &match_word,
                         &under_sextrigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.188: a sextrigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a sextrigintillion", "ninety
                        // sextrigintillion", "six hundred
                        // sextrigintillion") joined to
                        // "sextrigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine quinquetrigintillion nine
                        // hundred ninety-nine
                        // quattuortrigintillion nine hundred
                        // ninety-nine tretrigintillion
                        // nine hundred ninety-nine
                        // duotrigintillion nine hundred
                        // ninety-nine untrigintillion nine
                        // hundred ninety-nine trigintillion nine
                        // hundred ninety-nine novemvigintillion nine
                        // hundred ninety-nine octovigintillion nine
                        // hundred ninety-nine septenvigintillion nine
                        // hundred ninety-nine sexvigintillion nine
                        // hundred ninety-nine quinquavigintillion nine
                        // hundred ninety-nine quattuorvigintillion nine
                        // hundred ninety-nine unununvigintillion nine
                        // hundred ninety-nine ununvigintillion nine
                        // hundred ninety-nine unvigintillion nine
                        // hundred ninety-nine vigintillion nine
                        // hundred ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // sextrigintillion five hundred
                        // quinquetrigintillion", "one
                        // sextrigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "sextrigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the quinquetrigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "sextrigintillion"
                        // ("one-sextrigintillion",
                        // "twenty-one-sextrigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e113)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // one hundred eleven digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t sextrigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (sextrigintillion_at < end &&
                                value[sextrigintillion_at] ==
                                    '-') {
                                ++sextrigintillion_at;
                                joined = true;
                            } else if (
                                sextrigintillion_at < end &&
                                (value[sextrigintillion_at] ==
                                     ' ' ||
                                 value[sextrigintillion_at] ==
                                     '\t')) {
                                while (
                                    sextrigintillion_at < end &&
                                    (value[sextrigintillion_at] ==
                                         ' ' ||
                                     value[sextrigintillion_at] ==
                                         '\t'))
                                    ++sextrigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(sextrigintillion_at,
                                           "sextrigintillion")) {
                                const size_t
                                    sextrigintillion_end =
                                        sextrigintillion_at + 16;
                                if (sextrigintillion_end <
                                        end &&
                                    (value[sextrigintillion_end] ==
                                         ' ' ||
                                     value[sextrigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[sextrigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        sextrigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_sextrigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                111 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(111,
                                                    '0');
                                    return {
                                        sextrigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_sextrigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_octotrigintillion_at =
                        [&value, end, &match_word,
                         &under_septentrigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.189: a septentrigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a septentrigintillion", "ninety
                        // septentrigintillion", "six hundred
                        // septentrigintillion") joined to
                        // "septentrigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine sextrigintillion nine
                        // hundred ninety-nine
                        // quinquetrigintillion nine hundred
                        // ninety-nine quattuortrigintillion
                        // nine hundred ninety-nine
                        // tretrigintillion nine hundred
                        // ninety-nine duotrigintillion nine
                        // hundred ninety-nine untrigintillion nine
                        // hundred ninety-nine trigintillion nine
                        // hundred ninety-nine novemvigintillion nine
                        // hundred ninety-nine octovigintillion nine
                        // hundred ninety-nine septenvigintillion nine
                        // hundred ninety-nine sexvigintillion nine
                        // hundred ninety-nine quinquavigintillion nine
                        // hundred ninety-nine ununununvigintillion nine
                        // hundred ninety-nine unununvigintillion nine
                        // hundred ninety-nine ununvigintillion nine
                        // hundred ninety-nine unvigintillion nine
                        // hundred ninety-nine vigintillion nine
                        // hundred ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // septentrigintillion five hundred
                        // sextrigintillion", "one
                        // septentrigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "septentrigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the sextrigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "septentrigintillion"
                        // ("one-septentrigintillion",
                        // "twenty-one-septentrigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e116)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // one hundred fourteen digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t septentrigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (septentrigintillion_at < end &&
                                value[septentrigintillion_at] ==
                                    '-') {
                                ++septentrigintillion_at;
                                joined = true;
                            } else if (
                                septentrigintillion_at < end &&
                                (value[septentrigintillion_at] ==
                                     ' ' ||
                                 value[septentrigintillion_at] ==
                                     '\t')) {
                                while (
                                    septentrigintillion_at < end &&
                                    (value[septentrigintillion_at] ==
                                         ' ' ||
                                     value[septentrigintillion_at] ==
                                         '\t'))
                                    ++septentrigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(septentrigintillion_at,
                                           "septentrigintillion")) {
                                const size_t
                                    septentrigintillion_end =
                                        septentrigintillion_at + 19;
                                if (septentrigintillion_end <
                                        end &&
                                    (value[septentrigintillion_end] ==
                                         ' ' ||
                                     value[septentrigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[septentrigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        septentrigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_septentrigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                114 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(114,
                                                    '0');
                                    return {
                                        septentrigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_septentrigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_novemtrigintillion_at =
                        [&value, end, &match_word,
                         &under_octotrigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.190: a octotrigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a octotrigintillion", "ninety
                        // octotrigintillion", "six hundred
                        // octotrigintillion") joined to
                        // "octotrigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine septentrigintillion nine
                        // hundred ninety-nine
                        // sextrigintillion nine hundred
                        // ninety-nine quinquetrigintillion
                        // nine hundred ninety-nine
                        // quattuortrigintillion nine hundred
                        // ninety-nine tretrigintillion nine
                        // hundred ninety-nine duotrigintillion nine
                        // hundred ninety-nine untrigintillion nine
                        // hundred ninety-nine trigintillion nine
                        // hundred ninety-nine novemvigintillion nine
                        // hundred ninety-nine octovigintillion nine
                        // hundred ninety-nine septenvigintillion nine
                        // hundred ninety-nine sexvigintillion nine
                        // hundred ninety-nine unununununvigintillion nine
                        // hundred ninety-nine ununununvigintillion nine
                        // hundred ninety-nine unununvigintillion nine
                        // hundred ninety-nine ununvigintillion nine
                        // hundred ninety-nine unvigintillion nine
                        // hundred ninety-nine vigintillion nine
                        // hundred ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // octotrigintillion five hundred
                        // septentrigintillion", "one
                        // octotrigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "octotrigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the septentrigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "octotrigintillion"
                        // ("one-octotrigintillion",
                        // "twenty-one-octotrigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e119)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // one hundred seventeen digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t octotrigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (octotrigintillion_at < end &&
                                value[octotrigintillion_at] ==
                                    '-') {
                                ++octotrigintillion_at;
                                joined = true;
                            } else if (
                                octotrigintillion_at < end &&
                                (value[octotrigintillion_at] ==
                                     ' ' ||
                                 value[octotrigintillion_at] ==
                                     '\t')) {
                                while (
                                    octotrigintillion_at < end &&
                                    (value[octotrigintillion_at] ==
                                         ' ' ||
                                     value[octotrigintillion_at] ==
                                         '\t'))
                                    ++octotrigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(octotrigintillion_at,
                                           "octotrigintillion")) {
                                const size_t
                                    octotrigintillion_end =
                                        octotrigintillion_at + 17;
                                if (octotrigintillion_end <
                                        end &&
                                    (value[octotrigintillion_end] ==
                                         ' ' ||
                                     value[octotrigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[octotrigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        octotrigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_octotrigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                117 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(117,
                                                    '0');
                                    return {
                                        octotrigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_octotrigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_quadragintillion_at =
                        [&value, end, &match_word,
                         &under_novemtrigintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.191: a novemtrigintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a novemtrigintillion", "ninety
                        // novemtrigintillion", "six hundred
                        // novemtrigintillion") joined to
                        // "novemtrigintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine octotrigintillion nine
                        // hundred ninety-nine
                        // septentrigintillion nine hundred
                        // ninety-nine sextrigintillion
                        // nine hundred ninety-nine
                        // quinquetrigintillion nine hundred
                        // ninety-nine quattuortrigintillion nine
                        // hundred ninety-nine tretrigintillion nine
                        // hundred ninety-nine duotrigintillion nine
                        // hundred ninety-nine untrigintillion nine
                        // hundred ninety-nine trigintillion nine
                        // hundred ninety-nine novemvigintillion nine
                        // hundred ninety-nine octovigintillion nine
                        // hundred ninety-nine septenvigintillion nine
                        // hundred ninety-nine ununununununvigintillion nine
                        // hundred ninety-nine unununununvigintillion nine
                        // hundred ninety-nine ununununvigintillion nine
                        // hundred ninety-nine unununvigintillion nine
                        // hundred ninety-nine ununvigintillion nine
                        // hundred ninety-nine unvigintillion nine
                        // hundred ninety-nine vigintillion nine
                        // hundred ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // novemtrigintillion five hundred
                        // octotrigintillion", "one
                        // novemtrigintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "novemtrigintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the octotrigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "novemtrigintillion"
                        // ("one-novemtrigintillion",
                        // "twenty-one-novemtrigintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e122)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // one hundred twenty digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t novemtrigintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (novemtrigintillion_at < end &&
                                value[novemtrigintillion_at] ==
                                    '-') {
                                ++novemtrigintillion_at;
                                joined = true;
                            } else if (
                                novemtrigintillion_at < end &&
                                (value[novemtrigintillion_at] ==
                                     ' ' ||
                                 value[novemtrigintillion_at] ==
                                     '\t')) {
                                while (
                                    novemtrigintillion_at < end &&
                                    (value[novemtrigintillion_at] ==
                                         ' ' ||
                                     value[novemtrigintillion_at] ==
                                         '\t'))
                                    ++novemtrigintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(novemtrigintillion_at,
                                           "novemtrigintillion")) {
                                const size_t
                                    novemtrigintillion_end =
                                        novemtrigintillion_at + 18;
                                if (novemtrigintillion_end <
                                        end &&
                                    (value[novemtrigintillion_end] ==
                                         ' ' ||
                                     value[novemtrigintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[novemtrigintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        novemtrigintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_novemtrigintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                120 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(120,
                                                    '0');
                                    return {
                                        novemtrigintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_novemtrigintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_unquadragintillion_at =
                        [&value, end, &match_word,
                         &under_quadragintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.192: a quadragintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a quadragintillion", "ninety
                        // quadragintillion", "six hundred
                        // quadragintillion") joined to
                        // "quadragintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine novemtrigintillion nine
                        // hundred ninety-nine
                        // octotrigintillion nine hundred
                        // ninety-nine septentrigintillion
                        // nine hundred ninety-nine
                        // sextrigintillion nine hundred
                        // ninety-nine quinquetrigintillion nine
                        // hundred ninety-nine quattuortrigintillion nine
                        // hundred ninety-nine tretrigintillion nine
                        // hundred ninety-nine duotrigintillion nine
                        // hundred ninety-nine untrigintillion nine
                        // hundred ninety-nine trigintillion nine
                        // hundred ninety-nine novemvigintillion nine
                        // hundred ninety-nine octovigintillion nine
                        // hundred ninety-nine unununununduovigintillion nine
                        // hundred ninety-nine ununununduovigintillion nine
                        // hundred ninety-nine unununduovigintillion nine
                        // hundred ninety-nine ununduovigintillion nine
                        // hundred ninety-nine unduovigintillion nine
                        // hundred ninety-nine duovigintillion nine
                        // hundred ninety-nine unvigintillion nine
                        // hundred ninety-nine vigintillion nine
                        // hundred ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // quadragintillion five hundred
                        // novemtrigintillion", "one
                        // quadragintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "quadragintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the novemtrigintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "quadragintillion"
                        // ("one-quadragintillion",
                        // "twenty-one-quadragintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e125)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // one hundred twenty-three digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t quadragintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (quadragintillion_at < end &&
                                value[quadragintillion_at] ==
                                    '-') {
                                ++quadragintillion_at;
                                joined = true;
                            } else if (
                                quadragintillion_at < end &&
                                (value[quadragintillion_at] ==
                                     ' ' ||
                                 value[quadragintillion_at] ==
                                     '\t')) {
                                while (
                                    quadragintillion_at < end &&
                                    (value[quadragintillion_at] ==
                                         ' ' ||
                                     value[quadragintillion_at] ==
                                         '\t'))
                                    ++quadragintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(quadragintillion_at,
                                           "quadragintillion")) {
                                const size_t
                                    quadragintillion_end =
                                        quadragintillion_at + 16;
                                if (quadragintillion_end <
                                        end &&
                                    (value[quadragintillion_end] ==
                                         ' ' ||
                                     value[quadragintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[quadragintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        quadragintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_quadragintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                123 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(123,
                                                    '0');
                                    return {
                                        quadragintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_quadragintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    const auto under_duoquadragintillion_at =
                        [&value, end, &match_word,
                         &under_unquadragintillion_at,
                         &under_thousand_at,
                         &word_number_digits](
                            size_t at,
                            bool hyphen_terminator =
                                false)
                        -> std::pair<size_t, uint64_t> {
                        // M19.193: an unquadragintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("an unquadragintillion", "ninety
                        // unquadragintillion", "six hundred
                        // unquadragintillion") joined to
                        // "unquadragintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine quadragintillion nine
                        // hundred ninety-nine
                        // novemtrigintillion nine hundred
                        // ninety-nine octotrigintillion
                        // nine hundred ninety-nine
                        // septentrigintillion nine hundred
                        // ninety-nine sextrigintillion nine
                        // hundred ninety-nine quinquetrigintillion nine
                        // hundred ninety-nine quattuortrigintillion nine
                        // hundred ninety-nine tretrigintillion nine
                        // hundred ninety-nine duotrigintillion nine
                        // hundred ninety-nine untrigintillion nine
                        // hundred ninety-nine trigintillion nine
                        // hundred ninety-nine novemvigintillion nine
                        // hundred ninety-nine octovigintillion nine
                        // hundred ninety-nine septenvigintillion nine
                        // hundred ninety-nine sexvigintillion nine
                        // hundred ninety-nine quinquavigintillion nine
                        // hundred ninety-nine quattuorvigintillion nine
                        // hundred ninety-nine trevigintillion nine
                        // hundred ninety-nine duovigintillion nine
                        // hundred ninety-nine unvigintillion nine
                        // hundred ninety-nine vigintillion nine
                        // hundred ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // unquadragintillion five hundred
                        // quadragintillion", "one
                        // unquadragintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "unquadragintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the quadragintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "unquadragintillion"
                        // ("one-unquadragintillion",
                        // "twenty-one-unquadragintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e128)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // one hundred twenty-six digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t unquadragintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (unquadragintillion_at < end &&
                                value[unquadragintillion_at] ==
                                    '-') {
                                ++unquadragintillion_at;
                                joined = true;
                            } else if (
                                unquadragintillion_at < end &&
                                (value[unquadragintillion_at] ==
                                     ' ' ||
                                 value[unquadragintillion_at] ==
                                     '\t')) {
                                while (
                                    unquadragintillion_at < end &&
                                    (value[unquadragintillion_at] ==
                                         ' ' ||
                                     value[unquadragintillion_at] ==
                                         '\t'))
                                    ++unquadragintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(unquadragintillion_at,
                                           "unquadragintillion")) {
                                const size_t
                                    unquadragintillion_end =
                                        unquadragintillion_at + 18;
                                if (unquadragintillion_end <
                                        end &&
                                    (value[unquadragintillion_end] ==
                                         ' ' ||
                                     value[unquadragintillion_end] ==
                                         '\t' ||
                                     (hyphen_terminator &&
                                      value[unquadragintillion_end] ==
                                          '-'))) {
                                    size_t remainder_at =
                                        unquadragintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_unquadragintillion_at(
                                                  number_at,
                                                  hyphen_terminator);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                126 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(126,
                                                    '0');
                                    return {
                                        unquadragintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_unquadragintillion_at(
                                at, hyphen_terminator);
                        }
                        return {0, 0};
                    };
                    {
                        // M19.194: a duoquadragintillion word
                        // number — a multiplier one
                        // through nine hundred
                        // ninety-nine or the article
                        // ("a duoquadragintillion", "ninety
                        // duoquadragintillion", "six hundred
                        // duoquadragintillion") joined to
                        // "duoquadragintillion" by one hyphen
                        // or by spaces/tabs, then an
                        // optional remainder one
                        // through nine hundred
                        // ninety-nine unquadragintillion nine
                        // hundred ninety-nine
                        // quadragintillion nine hundred
                        // ninety-nine novemtrigintillion
                        // nine hundred ninety-nine
                        // octotrigintillion nine hundred
                        // ninety-nine septentrigintillion nine
                        // hundred ninety-nine sextrigintillion nine
                        // hundred ninety-nine quinquetrigintillion nine
                        // hundred ninety-nine quattuortrigintillion nine
                        // hundred ninety-nine tretrigintillion nine
                        // hundred ninety-nine duotrigintillion nine
                        // hundred ninety-nine untrigintillion nine
                        // hundred ninety-nine trigintillion nine
                        // hundred ninety-nine novemvigintillion nine
                        // hundred ninety-nine octovigintillion nine
                        // hundred ninety-nine septenvigintillion nine
                        // hundred ninety-nine sexvigintillion nine
                        // hundred ninety-nine quinquavigintillion nine
                        // hundred ninety-nine quattuorvigintillion nine
                        // hundred ninety-nine trevigintillion nine
                        // hundred ninety-nine duovigintillion nine
                        // hundred ninety-nine unvigintillion nine
                        // hundred ninety-nine vigintillion nine
                        // hundred ninety-nine novemdecillion nine
                        // hundred ninety-nine octodecillion nine
                        // hundred ninety-nine septendecillion nine
                        // hundred ninety-nine sexdecillion nine
                        // hundred ninety-nine quindecillion nine
                        // hundred ninety-nine quattuordecillion nine
                        // hundred ninety-nine tredecillion nine
                        // hundred ninety-nine duodecillion nine
                        // hundred ninety-nine undecillion nine
                        // hundred ninety-nine decillion nine
                        // hundred ninety-nine nonillion nine
                        // hundred ninety-nine octillion nine
                        // hundred ninety-nine septillion nine
                        // hundred ninety-nine sextillion
                        // nine hundred ninety-nine
                        // quintillion nine hundred ninety-nine
                        // quadrillion nine hundred
                        // ninety-nine trillion nine
                        // hundred
                        // ninety-nine billion nine
                        // hundred ninety-nine
                        // million nine hundred
                        // ninety-nine thousand nine
                        // hundred ninety-nine after
                        // spaces/tabs, with or
                        // without "and" ("one
                        // duoquadragintillion five hundred
                        // unquadragintillion", "one
                        // duoquadragintillion and five"). The
                        // whole form must be
                        // followed by spaces/tabs
                        // (its unit). A bare
                        // "duoquadragintillion", a zero or
                        // mis-formed multiplier, and
                        // a zero, bare-hundred,
                        // article, or missing
                        // remainder never match
                        // here; the unquadragintillion form
                        // then fails on what follows
                        // it. A hyphen may terminate
                        // the multiplier only as
                        // the join to "duoquadragintillion"
                        // ("one-duoquadragintillion",
                        // "twenty-one-duoquadragintillion");
                        // any other hyphen then
                        // fails at the unit. The
                        // value (up to ~9.99e131)
                        // overflows uint64_t, so the
                        // exact digit string —
                        // multiplier digits plus the
                        // remainder zero-padded to
                        // one hundred twenty-nine digits — is
                        // carried in
                        // word_number_digits and the
                        // returned value saturates
                        // at 1e18, divisible by
                        // every sub-millisecond
                        // scale; exactness is judged
                        // from the digit string at
                        // the component, so an
                        // inexact remainder stays
                        // not-a-count.
                        auto multiplier =
                            under_thousand_at(at,
                                              true);
                        if (multiplier.first == 0) {
                            static const char* const
                                kArticles[] = {"an",
                                               "a"};
                            for (const char* article :
                                 kArticles) {
                                const std::string word =
                                    article;
                                if (match_word(at,
                                               article) &&
                                    at + word.size() <
                                        end &&
                                    (value[at +
                                           word.size()] ==
                                         ' ' ||
                                     value[at +
                                           word.size()] ==
                                         '\t' ||
                                     value[at +
                                           word.size()] ==
                                         '-')) {
                                    multiplier = {
                                        word.size(), 1};
                                    break;
                                }
                            }
                        }
                        if (multiplier.first > 0) {
                            size_t duoquadragintillion_at =
                                at + multiplier.first;
                            bool joined = false;
                            if (duoquadragintillion_at < end &&
                                value[duoquadragintillion_at] ==
                                    '-') {
                                ++duoquadragintillion_at;
                                joined = true;
                            } else if (
                                duoquadragintillion_at < end &&
                                (value[duoquadragintillion_at] ==
                                     ' ' ||
                                 value[duoquadragintillion_at] ==
                                     '\t')) {
                                while (
                                    duoquadragintillion_at < end &&
                                    (value[duoquadragintillion_at] ==
                                         ' ' ||
                                     value[duoquadragintillion_at] ==
                                         '\t'))
                                    ++duoquadragintillion_at;
                                joined = true;
                            }
                            if (joined &&
                                match_word(duoquadragintillion_at,
                                           "duoquadragintillion")) {
                                const size_t
                                    duoquadragintillion_end =
                                        duoquadragintillion_at + 19;
                                if (duoquadragintillion_end <
                                        end &&
                                    (value[duoquadragintillion_end] ==
                                         ' ' ||
                                     value[duoquadragintillion_end] ==
                                         '\t')) {
                                    size_t remainder_at =
                                        duoquadragintillion_end;
                                    while (
                                        remainder_at <
                                            end &&
                                        (value[remainder_at] ==
                                             ' ' ||
                                         value[remainder_at] ==
                                             '\t'))
                                        ++remainder_at;
                                    size_t number_at =
                                        remainder_at;
                                    if (match_word(
                                            remainder_at,
                                            "and") &&
                                        remainder_at + 3 <
                                            end &&
                                        (value[remainder_at +
                                               3] == ' ' ||
                                         value[remainder_at +
                                               3] ==
                                             '\t')) {
                                        number_at =
                                            remainder_at +
                                            3;
                                        while (
                                            number_at <
                                                end &&
                                            (value[number_at] ==
                                                 ' ' ||
                                             value[number_at] ==
                                                 '\t'))
                                            ++number_at;
                                    }
                                    const bool
                                        article_remainder =
                                            (match_word(
                                                 number_at,
                                                 "an") &&
                                             number_at + 2 <
                                                 end &&
                                             (value[number_at +
                                                    2] ==
                                                  ' ' ||
                                              value[number_at +
                                                    2] ==
                                                  '\t' ||
                                              value[number_at +
                                                    2] ==
                                                  '-')) ||
                                            (match_word(
                                                 number_at,
                                                 "a") &&
                                             number_at + 1 <
                                                 end &&
                                             (value[number_at +
                                                    1] ==
                                                  ' ' ||
                                              value[number_at +
                                                    1] ==
                                                  '\t' ||
                                              value[number_at +
                                                    1] ==
                                                  '-'));
                                    const auto remainder =
                                        article_remainder
                                            ? std::pair<
                                                  size_t,
                                                  uint64_t>{
                                                  0, 0}
                                            : under_duoquadragintillion_at(
                                                  number_at);
                                    if (remainder.first >
                                        0) {
                                        const std::string
                                            remainder_digits =
                                                word_number_digits
                                                        .empty()
                                                    ? std::to_string(
                                                          remainder
                                                              .second)
                                                    : word_number_digits;
                                        word_number_digits =
                                            std::to_string(
                                                multiplier
                                                    .second) +
                                            std::string(
                                                129 -
                                                    remainder_digits
                                                        .size(),
                                                '0') +
                                            remainder_digits;
                                        return {
                                            number_at -
                                                    at +
                                                remainder
                                                    .first,
                                            1000000000000000000ULL};
                                    }
                                    word_number_digits =
                                        std::to_string(
                                            multiplier
                                                .second) +
                                        std::string(129,
                                                    '0');
                                    return {
                                        duoquadragintillion_end -
                                            at,
                                        1000000000000000000ULL};
                                }
                            }
                            return under_duoquadragintillion_at(at);
                        }
                    }
                    for (size_t w = 0;
                         w < sizeof(kWords) /
                                 sizeof(kWords[0]);
                         ++w) {
                        const std::string word =
                            kWords[w];
                        if (at + word.size() >= end)
                            continue;
                        bool match = true;
                        for (size_t i = 0;
                             i < word.size(); ++i) {
                            char c = value[at + i];
                            if (c >= 'A' && c <= 'Z')
                                c = static_cast<char>(
                                    c - 'A' + 'a');
                            if (c != word[i]) {
                                match = false;
                                break;
                            }
                        }
                        if (!match) continue;
                        const char after =
                            value[at + word.size()];
                        // M19.150: a tens word may
                        // join a ones word
                        // ("twenty-one", "twenty
                        // one") for 21..99. The join
                        // is one hyphen or
                        // spaces/tabs, and the ones
                        // word must itself be
                        // followed by spaces/tabs,
                        // so "twenty-zero",
                        // "twenty-ten",
                        // "twenty--one",
                        // "twenty- one", and
                        // "twenty-one-two" never
                        // match here (the tens word
                        // alone then fails on what
                        // follows it).
                        if (kValues[w] >= 20 &&
                            kValues[w] % 10 == 0 &&
                            (after == '-' ||
                             after == ' ' ||
                             after == '\t')) {
                            size_t ones_at =
                                at + word.size();
                            if (after == '-') {
                                ++ones_at;
                            } else {
                                while (ones_at < end &&
                                       (value[ones_at] ==
                                            ' ' ||
                                        value[ones_at] ==
                                            '\t'))
                                    ++ones_at;
                            }
                            static const char* const
                                kOnes[] = {
                                    "one", "two",
                                    "three", "four",
                                    "five", "six",
                                    "seven", "eight",
                                    "nine"};
                            for (size_t o = 0; o < 9;
                                 ++o) {
                                const std::string ones =
                                    kOnes[o];
                                if (ones_at +
                                        ones.size() >=
                                    end)
                                    continue;
                                bool ones_match = true;
                                for (size_t i = 0;
                                     i < ones.size();
                                     ++i) {
                                    char c = value
                                        [ones_at + i];
                                    if (c >= 'A' &&
                                        c <= 'Z')
                                        c = static_cast<
                                            char>(
                                            c - 'A' +
                                            'a');
                                    if (c != ones[i]) {
                                        ones_match =
                                            false;
                                        break;
                                    }
                                }
                                if (!ones_match)
                                    continue;
                                const char ones_after =
                                    value[ones_at +
                                          ones.size()];
                                if (ones_after == ' ' ||
                                    ones_after ==
                                        '\t')
                                    return {
                                        ones_at - at +
                                            ones.size(),
                                        kValues[w] +
                                            o + 1};
                            }
                        }
                        if (after == ' ' ||
                            after == '\t')
                            return {word.size(),
                                    kValues[w]};
                    }
                    return {0, 0};
                };
                size_t cmp = start;
                bool cmp_plus = false;
                if (value[cmp] == '+') {
                    cmp_plus = true;
                    ++cmp;
                }
                if (cmp < end &&
                    ((value[cmp] >= '0' &&
                      value[cmp] <= '9') ||
                     (!cmp_plus &&
                      word_number_at(cmp).first >
                          0))) {
                    static const char* const
                        kFortnightWords[] = {
                            "fortnights", "fortnight",
                            "fn"};
                    static const char* const kWeekWords[] =
                        {"weeks", "week", "w"};
                    static const char* const kDayWords[] =
                        {"days", "day", "d"};
                    static const char* const kHourWords[] =
                        {"hours", "hour", "hrs", "hr",
                         "h"};
                    static const char* const
                        kMinuteWords[] = {"minutes",
                                          "minute",
                                          "mins", "min",
                                          "m"};
                    static const char* const
                        kSecondWords[] = {"seconds",
                                          "second",
                                          "secs", "sec",
                                          "s"};
                    static const char* const
                        kDeciWords[] = {"deciseconds",
                                        "decisecond",
                                        "dsecs", "dsec",
                                        "ds"};
                    static const char* const
                        kCentiWords[] = {"centiseconds",
                                         "centisecond",
                                         "csecs", "csec",
                                         "cs"};
                    static const char* const
                        kMilliWords[] = {"milliseconds",
                                         "millisecond",
                                         "msecs", "msec",
                                         "ms"};
                    static const char* const
                        kMicroWords[] = {"microseconds",
                                         "microsecond",
                                         "usecs", "usec",
                                         "us"};
                    static const char* const
                        kNanoWords[] = {"nanoseconds",
                                        "nanosecond",
                                        "nsecs", "nsec",
                                        "ns"};
                    static const char* const
                        kPicoWords[] = {"picoseconds",
                                        "picosecond",
                                        "psecs", "psec",
                                        "ps"};
                    static const char* const
                        kFemtoWords[] = {"femtoseconds",
                                         "femtosecond",
                                         "fsecs", "fsec",
                                         "fs"};
                    static const char* const
                        kAttoWords[] = {"attoseconds",
                                        "attosecond",
                                        "asecs", "asec",
                                        "as"};
                    static const char* const
                        kZeptoWords[] = {"zeptoseconds",
                                         "zeptosecond",
                                         "zsecs", "zsec",
                                         "zs"};
                    static const char* const
                        kYoctoWords[] = {"yoctoseconds",
                                         "yoctosecond",
                                         "ysecs", "ysec",
                                         "ys"};
                    static const char* const
                        kRontoWords[] = {"rontoseconds",
                                         "rontosecond",
                                         "rsecs", "rsec",
                                         "rs"};
                    static const char* const
                        kQuectoWords[] = {"quectoseconds",
                                          "quectosecond",
                                          "qsecs", "qsec",
                                          "qs"};
                    size_t k = cmp;
                    int last_order = -1;
                    int components = 0;
                    bool fraction_seen = false;
                    bool word_used = false;
                    bool compound = true;
                    uint64_t total_milli_seconds = 0;
                    while (k < end) {
                        if (fraction_seen) {
                            compound = false;
                            break;
                        }
                        uint64_t whole = 0;
                        bool any_digit = false;
                        std::string whole_digits;
                        // M19.146/M19.147: a word
                        // number here is that number,
                        // digit string included so
                        // the sub-millisecond
                        // exactness checks see the
                        // same component as typed
                        // digits. The spaces/tabs
                        // after it are the
                        // number-to-unit separator
                        // below; a following word
                        // that is no unit (a second
                        // word number, digits, a
                        // fraction point) fails
                        // there.
                        const auto word_number =
                            word_number_at(k);
                        // M19.157: a quintillion
                        // form's exact digit string
                        // stands in for the saturated
                        // whole, so sub-millisecond
                        // exactness sees the true
                        // trailing zeros.
                        const bool whole_word_digits =
                            word_number.first > 0 &&
                            !word_number_digits.empty();
                        if (word_number.first > 0) {
                            word_used = true;
                            whole = word_number.second;
                            any_digit = true;
                            whole_digits =
                                whole_word_digits
                                    ? word_number_digits
                                    : std::to_string(
                                          whole);
                            k += word_number.first;
                        }
                        for (; k < end; ++k) {
                            const char c = value[k];
                            if (c < '0' || c > '9') break;
                            any_digit = true;
                            whole_digits += c;
                            // Saturation bound past the
                            // femtosecond cap
                            // (600000000000000000fs), so
                            // a huge component stays
                            // over-cap. whole is
                            // uint64_t: the last
                            // multiply takes it to at
                            // most 10000000000000000009,
                            // inside uint64_t, and the
                            // millisecond total below
                            // saturates its addition, so
                            // no total can overflow.
                            if (whole <=
                                1000000000000000000ULL)
                                whole = whole * 10 +
                                    static_cast<uint64_t>(
                                        c - '0');
                        }
                        if (!any_digit) {
                            compound = false;
                            break;
                        }
                        size_t whole_trailing_zeros = 0;
                        while (whole_trailing_zeros <
                                   whole_digits.size() &&
                               whole_digits[whole_digits
                                                .size() -
                                            1 -
                                            whole_trailing_zeros] ==
                                   '0')
                            ++whole_trailing_zeros;
                        std::string frac_digits;
                        if (k < end && value[k] == '.') {
                            ++k;
                            for (; k < end; ++k) {
                                const char c = value[k];
                                if (c < '0' || c > '9')
                                    break;
                                frac_digits += c;
                            }
                            if (frac_digits.empty() ||
                                frac_digits.size() > 3) {
                                compound = false;
                                break;
                            }
                            fraction_seen = true;
                        }
                        // M19.112: spaces/tabs may sit
                        // between the number (fraction
                        // included) and its unit. A
                        // separator not followed by a
                        // letter leaves the word empty
                        // and the compound fails below.
                        while (k < end &&
                               (value[k] == ' ' ||
                                value[k] == '\t'))
                            ++k;
                        std::string word;
                        for (; k < end; ++k) {
                            char c = value[k];
                            if (c >= 'A' && c <= 'Z')
                                c = static_cast<char>(
                                    c - 'A' + 'a');
                            if (c < 'a' || c > 'z')
                                break;
                            word += c;
                        }
                        int order = -1;
                        const char* const* words[18] = {
                            kFortnightWords, kWeekWords,
                            kDayWords, kHourWords,
                            kMinuteWords, kSecondWords,
                            kDeciWords, kCentiWords,
                            kMilliWords, kMicroWords,
                            kNanoWords, kPicoWords,
                            kFemtoWords, kAttoWords,
                            kZeptoWords, kYoctoWords,
                            kRontoWords, kQuectoWords};
                        const size_t word_counts[18] = {
                            3, 3, 3, 5, 5, 5, 5, 5, 5,
                            5, 5, 5, 5, 5, 5, 5, 5, 5};
                        for (int o = 0; o < 18; ++o)
                            for (size_t w = 0;
                                 w < word_counts[o];
                                 ++w)
                                if (word ==
                                    words[o][w])
                                    order = o;
                        if (order < 0 ||
                            order <= last_order) {
                            compound = false;
                            break;
                        }
                        last_order = order;
                        ++components;
                        while (frac_digits.size() < 3)
                            frac_digits += '0';
                        uint64_t frac_milli = 0;
                        for (char c : frac_digits)
                            frac_milli = frac_milli * 10 +
                                static_cast<uint64_t>(
                                    c - '0');
                        if (order == 6) {
                            // Deciseconds are tenths of
                            // a second: thousandths of
                            // one convert only as a
                            // whole millisecond count.
                            if (frac_milli % 10 != 0) {
                                compound = false;
                                break;
                            }
                            if (whole > 10000000ULL)
                                total_milli_seconds +=
                                    10000000000ULL;
                            else
                                total_milli_seconds +=
                                    whole * 100 +
                                    frac_milli / 10;
                        } else if (order == 7) {
                            // Centiseconds are hundredths
                            // of a second: thousandths of
                            // one convert only as a
                            // whole millisecond count.
                            if (frac_milli % 100 != 0) {
                                compound = false;
                                break;
                            }
                            if (whole > 100000000ULL)
                                total_milli_seconds +=
                                    10000000000ULL;
                            else
                                total_milli_seconds +=
                                    whole * 10 +
                                    frac_milli / 100;
                        } else if (order == 8) {
                            // Milliseconds are already
                            // thousandths of a second; a
                            // fraction of one is below
                            // that exactness.
                            if (frac_milli != 0) {
                                compound = false;
                                break;
                            }
                            // The femtosecond-raised
                            // saturation bound lets a
                            // millisecond component
                            // reach ~1e19; saturate
                            // the total (already far
                            // over-cap) instead of
                            // adding it whole.
                            if (whole > 10000000000ULL)
                                total_milli_seconds +=
                                    10000000000ULL;
                            else
                                total_milli_seconds +=
                                    whole;
                        } else if (order == 9) {
                            // Microseconds convert only
                            // as a whole millisecond
                            // count; anything finer is
                            // below thousandth exactness.
                            if (frac_milli != 0 ||
                                whole % 1000 != 0 ||
                                (whole_word_digits &&
                                 whole_trailing_zeros <
                                     3)) {
                                compound = false;
                                break;
                            }
                            total_milli_seconds +=
                                whole / 1000;
                        } else if (order == 10) {
                            // Nanoseconds convert only
                            // as a whole millisecond
                            // count; anything finer is
                            // below thousandth exactness.
                            if (frac_milli != 0 ||
                                whole % 1000000 != 0 ||
                                (whole_word_digits &&
                                 whole_trailing_zeros <
                                     6)) {
                                compound = false;
                                break;
                            }
                            total_milli_seconds +=
                                whole / 1000000;
                        } else if (order == 11) {
                            // Picoseconds convert only
                            // as a whole millisecond
                            // count; anything finer is
                            // below thousandth exactness.
                            if (frac_milli != 0 ||
                                whole % 1000000000ULL !=
                                    0 ||
                                (whole_word_digits &&
                                 whole_trailing_zeros <
                                     9)) {
                                compound = false;
                                break;
                            }
                            total_milli_seconds +=
                                whole / 1000000000ULL;
                        } else if (order == 12) {
                            // Femtoseconds convert only
                            // as a whole millisecond
                            // count; anything finer is
                            // below thousandth exactness.
                            if (frac_milli != 0 ||
                                whole %
                                        1000000000000ULL !=
                                    0 ||
                                (whole_word_digits &&
                                 whole_trailing_zeros <
                                     12)) {
                                compound = false;
                                break;
                            }
                            total_milli_seconds +=
                                whole / 1000000000000ULL;
                        } else if (order >= 13) {
                            // Attoseconds, zeptoseconds,
                            // yoctoseconds, rontoseconds,
                            // and quectoseconds convert only
                            // as a whole millisecond
                            // count; anything finer is
                            // below thousandth exactness.
                            // The cap counts overflow
                            // uint64_t, so convert from
                            // the digit string: exact
                            // means the last fifteen
                            // (attoseconds, 1 ms = 1e15
                            // as), eighteen
                            // (zeptoseconds, 1 ms = 1e18
                            // zs), twenty-one
                            // (yoctoseconds, 1 ms = 1e21
                            // ys), twenty-four
                            // (rontoseconds, 1 ms = 1e24
                            // rs), or twenty-seven
                            // (quectoseconds, 1 ms = 1e27
                            // qs) digits are all zero,
                            // and the digits before them
                            // are the millisecond count,
                            // saturated past the cap.
                            if (frac_milli != 0) {
                                compound = false;
                                break;
                            }
                            const size_t zeros =
                                order == 13 ? 15
                                : order == 14 ? 18
                                : order == 15 ? 21
                                : order == 16 ? 24 : 27;
                            const size_t first =
                                whole_digits.find_first_not_of(
                                    '0');
                            if (first !=
                                std::string::npos) {
                                const std::string digits =
                                    whole_digits.substr(
                                        first);
                                if (digits.size() <=
                                        zeros ||
                                    digits.substr(
                                        digits.size() -
                                        zeros) !=
                                        std::string(zeros,
                                                    '0')) {
                                    compound = false;
                                    break;
                                }
                                uint64_t milli = 0;
                                const size_t milli_end =
                                    digits.size() - zeros;
                                for (size_t d = 0;
                                     d < milli_end; ++d)
                                    if (milli <= 10000000ULL)
                                        milli =
                                            milli * 10 +
                                            static_cast<
                                                uint64_t>(
                                                digits[d] -
                                                '0');
                                total_milli_seconds +=
                                    milli;
                            }
                        } else {
                            const uint64_t per_unit =
                                order == 0 ? 1209600
                                : order == 1 ? 604800
                                : order == 2 ? 86400
                                : order == 3 ? 3600
                                : order == 4 ? 60 : 1;
                            // The raised saturation
                            // bound could overflow the
                            // hour scaling; a component
                            // this large is over-cap in
                            // any unit, so saturate the
                            // total instead.
                            if (whole > 10000000ULL)
                                total_milli_seconds +=
                                    10000000000ULL;
                            else
                                total_milli_seconds +=
                                    (whole * 1000 +
                                     frac_milli) *
                                    per_unit;
                        }
                        // M19.111: spaces/tabs may
                        // separate components — after
                        // a unit, before the next
                        // component's digits only. A
                        // separator not followed by
                        // digits is not an empty
                        // component.
                        // M19.113: the separator may
                        // instead be spaces/tabs, the
                        // conjunction "and"
                        // (case-insensitive), and
                        // spaces/tabs, before the
                        // next component's digits.
                        // M19.114: the separator may
                        // instead carry a comma after
                        // the unit, spaces/tabs around
                        // it, and then optionally
                        // "and" (Oxford style) —
                        // "and" still needs
                        // spaces/tabs on each side, so
                        // one glued to the comma or
                        // to the next digits is not
                        // consumed and the separator
                        // fails below. A doubled or
                        // trailing comma likewise
                        // leaves a non-digit next.
                        // M19.115: the separator may
                        // instead carry a plus sign
                        // after the unit, spaces/tabs
                        // around it, then the next
                        // component's digits — never
                        // mixed with comma or "and",
                        // so a doubled plus, or one
                        // beside either, leaves a
                        // non-digit next and the
                        // separator fails below.
                        // M19.116: the separator may
                        // instead carry a semicolon
                        // after the unit, spaces/tabs
                        // around it, then the next
                        // component's digits — never
                        // mixed with comma, plus, or
                        // "and", so a doubled
                        // semicolon, or one beside
                        // any of those, leaves a
                        // non-digit next and the
                        // separator fails below.
                        // M19.117: the separator may
                        // instead carry an ampersand
                        // after the unit, spaces/tabs
                        // around it, then the next
                        // component's digits — never
                        // mixed with comma, plus,
                        // semicolon, or "and", so a
                        // doubled ampersand, or one
                        // beside any of those, leaves
                        // a non-digit next and the
                        // separator fails below.
                        // M19.118: the separator may
                        // instead carry a pipe after
                        // the unit, spaces/tabs
                        // around it, then the next
                        // component's digits — never
                        // mixed with comma, plus,
                        // semicolon, ampersand, or
                        // "and", so a doubled pipe,
                        // or one beside any of those,
                        // leaves a non-digit next and
                        // the separator fails below.
                        // M19.119: the separator may
                        // instead carry a hyphen
                        // after the unit, spaces/tabs
                        // around it, then the next
                        // component's digits — never
                        // mixed with comma, plus,
                        // semicolon, ampersand, pipe,
                        // or "and", so a doubled
                        // hyphen, or one beside any
                        // of those, leaves a
                        // non-digit next and the
                        // separator fails below.
                        // M19.120: the separator may
                        // instead carry a slash
                        // after the unit, spaces/tabs
                        // around it, then the next
                        // component's digits — never
                        // mixed with comma, plus,
                        // semicolon, ampersand, pipe,
                        // hyphen, or "and", so a
                        // doubled slash, or one
                        // beside any of those, leaves
                        // a non-digit next and the
                        // separator fails below. A
                        // plain ratio has no unit
                        // before its slash and never
                        // reaches this separator.
                        // M19.121: the separator may
                        // instead carry a backslash
                        // after the unit, spaces/tabs
                        // around it, then the next
                        // component's digits — never
                        // mixed with comma, plus,
                        // semicolon, ampersand, pipe,
                        // hyphen, slash, or "and", so
                        // a doubled backslash, or one
                        // beside any of those, leaves
                        // a non-digit next and the
                        // separator fails below.
                        // M19.122: the separator may
                        // instead carry a colon after
                        // the unit, spaces/tabs
                        // around it, then the next
                        // component's digits — never
                        // mixed with comma, plus,
                        // semicolon, ampersand, pipe,
                        // hyphen, slash, backslash,
                        // or "and", so a doubled
                        // colon, or one beside any
                        // of those, leaves a
                        // non-digit next and the
                        // separator fails below. A
                        // plain clock duration has
                        // no unit before its colon
                        // and never reaches this
                        // separator.
                        // M19.123: the separator may
                        // instead carry an underscore
                        // after the unit, spaces/tabs
                        // around it, then the next
                        // component's digits — never
                        // mixed with comma, plus,
                        // semicolon, ampersand, pipe,
                        // hyphen, slash, backslash,
                        // colon, or "and", so a
                        // doubled underscore, or one
                        // beside any of those, leaves
                        // a non-digit next and the
                        // separator fails below.
                        // Underscore digit grouping
                        // has no unit before its
                        // underscore and never
                        // reaches this separator.
                        // M19.124: the separator may
                        // instead carry a tilde
                        // after the unit, spaces/tabs
                        // around it, then the next
                        // component's digits — never
                        // mixed with comma, plus,
                        // semicolon, ampersand, pipe,
                        // hyphen, slash, backslash,
                        // colon, underscore, or
                        // "and", so a doubled tilde,
                        // or one beside any of
                        // those, leaves a non-digit
                        // next and the separator
                        // fails below.
                        // M19.125: the separator may
                        // instead carry a caret
                        // after the unit, spaces/tabs
                        // around it, then the next
                        // component's digits — never
                        // mixed with comma, plus,
                        // semicolon, ampersand, pipe,
                        // hyphen, slash, backslash,
                        // colon, underscore, tilde, or
                        // "and", so a doubled caret,
                        // or one beside any of
                        // those, leaves a non-digit
                        // next and the separator
                        // fails below.
                        // M19.126: the separator may
                        // instead carry an asterisk
                        // after the unit, spaces/tabs
                        // around it, then the next
                        // component's digits — never
                        // mixed with comma, plus,
                        // semicolon, ampersand, pipe,
                        // hyphen, slash, backslash,
                        // colon, underscore, tilde,
                        // caret, or "and", so a
                        // doubled asterisk, or one
                        // beside any of those, leaves
                        // a non-digit next and the
                        // separator fails below.
                        // M19.129: the separator may
                        // instead carry an at sign
                        // after the unit, spaces/tabs
                        // around it, then the next
                        // component's digits — never
                        // mixed with comma, plus,
                        // semicolon, ampersand, pipe,
                        // hyphen, slash, backslash,
                        // colon, underscore, tilde,
                        // caret, asterisk, percent,
                        // hash, or "and", so a doubled
                        // at sign, or one beside any
                        // of those, leaves a non-digit
                        // next and the separator fails
                        // below.
                        // M19.131: the separator may
                        // instead carry a question
                        // mark after the unit,
                        // spaces/tabs around it, then
                        // the next component's digits
                        // — never mixed with comma,
                        // plus, semicolon, ampersand,
                        // pipe, hyphen, slash,
                        // backslash, colon,
                        // underscore, tilde, caret,
                        // asterisk, percent, hash,
                        // at sign, exclamation mark, or
                        // "and", so a
                        // doubled question mark,
                        // or one beside any of those,
                        // leaves a non-digit next and
                        // the separator fails below.
                        // M19.132: the separator may
                        // instead carry a dollar
                        // sign after the unit,
                        // spaces/tabs around it, then
                        // the next component's digits
                        // — never mixed with comma,
                        // plus, semicolon, ampersand,
                        // pipe, hyphen, slash,
                        // backslash, colon,
                        // underscore, tilde, caret,
                        // asterisk, percent, hash,
                        // at sign, exclamation mark, question
                        // mark, or
                        // "and", so a
                        // doubled dollar sign,
                        // or one beside any of those,
                        // leaves a non-digit next and
                        // the separator fails below.
                        // M19.138: the separator may
                        // instead carry a double
                        // quote after the unit,
                        // spaces/tabs around it, then
                        // the next component's digits
                        // — never mixed with comma,
                        // plus, semicolon, ampersand,
                        // pipe, hyphen, slash,
                        // backslash, colon,
                        // underscore, tilde, caret,
                        // asterisk, percent, hash,
                        // at sign, exclamation mark,
                        // question mark, dollar
                        // sign, equals sign,
                        // less-than sign,
                        // greater-than sign,
                        // backtick, single quote, or
                        // "and", so a doubled double
                        // quote, or one beside any
                        // of those, leaves a
                        // non-digit next and the
                        // separator fails below.
                        // M19.139: the separator may
                        // instead carry an open
                        // parenthesis after the
                        // unit, spaces/tabs around
                        // it, then the next
                        // component's digits
                        // — never mixed with comma,
                        // plus, semicolon, ampersand,
                        // pipe, hyphen, slash,
                        // backslash, colon,
                        // underscore, tilde, caret,
                        // asterisk, percent, hash,
                        // at sign, exclamation mark,
                        // question mark, dollar
                        // sign, equals sign,
                        // less-than sign,
                        // greater-than sign,
                        // backtick, single quote,
                        // double quote, or "and",
                        // so a doubled open
                        // parenthesis, or one
                        // beside any of those,
                        // leaves a non-digit next
                        // and the separator fails
                        // below.
                        // M19.140: the separator may
                        // instead carry a close
                        // parenthesis after the
                        // unit, spaces/tabs around
                        // it, then the next
                        // component's digits
                        // — never mixed with comma,
                        // plus, semicolon, ampersand,
                        // pipe, hyphen, slash,
                        // backslash, colon,
                        // underscore, tilde, caret,
                        // asterisk, percent, hash,
                        // at sign, exclamation mark,
                        // question mark, dollar
                        // sign, equals sign,
                        // less-than sign,
                        // greater-than sign,
                        // backtick, single quote,
                        // double quote, open
                        // parenthesis, or "and",
                        // so a doubled close
                        // parenthesis, or one
                        // beside any of those,
                        // leaves a non-digit next
                        // and the separator fails
                        // below.
                        // M19.145: the separator may
                        // instead carry a period
                        // after the
                        // unit, spaces/tabs around
                        // it, then the next
                        // component's digits
                        // — never mixed with comma,
                        // plus, semicolon, ampersand,
                        // pipe, hyphen, slash,
                        // backslash, colon,
                        // underscore, tilde, caret,
                        // asterisk, percent, hash,
                        // at sign, exclamation mark,
                        // question mark, dollar
                        // sign, equals sign,
                        // less-than sign,
                        // greater-than sign,
                        // backtick, single quote,
                        // double quote, open
                        // parenthesis, close
                        // parenthesis, open
                        // bracket, close
                        // bracket, open brace,
                        // close brace,
                        // or "and",
                        // so a doubled period,
                        // or one
                        // beside any of those,
                        // leaves a non-digit next
                        // and the separator fails
                        // below.
                        // M19.144: the separator may
                        // instead carry a close
                        // brace after the
                        // unit, spaces/tabs around
                        // it, then the next
                        // component's digits
                        // — never mixed with comma,
                        // plus, semicolon, ampersand,
                        // pipe, hyphen, slash,
                        // backslash, colon,
                        // underscore, tilde, caret,
                        // asterisk, percent, hash,
                        // at sign, exclamation mark,
                        // question mark, dollar
                        // sign, equals sign,
                        // less-than sign,
                        // greater-than sign,
                        // backtick, single quote,
                        // double quote, open
                        // parenthesis, close
                        // parenthesis, open
                        // bracket, close
                        // bracket, open brace,
                        // or "and",
                        // so a doubled close
                        // brace, or one
                        // beside any of those,
                        // leaves a non-digit next
                        // and the separator fails
                        // below.
                        // M19.143: the separator may
                        // instead carry an open
                        // brace after the
                        // unit, spaces/tabs around
                        // it, then the next
                        // component's digits
                        // — never mixed with comma,
                        // plus, semicolon, ampersand,
                        // pipe, hyphen, slash,
                        // backslash, colon,
                        // underscore, tilde, caret,
                        // asterisk, percent, hash,
                        // at sign, exclamation mark,
                        // question mark, dollar
                        // sign, equals sign,
                        // less-than sign,
                        // greater-than sign,
                        // backtick, single quote,
                        // double quote, open
                        // parenthesis, close
                        // parenthesis, open
                        // bracket, close
                        // bracket, or "and",
                        // so a doubled open
                        // brace, or one
                        // beside any of those,
                        // leaves a non-digit next
                        // and the separator fails
                        // below.
                        // M19.142: the separator may
                        // instead carry a close
                        // bracket after the
                        // unit, spaces/tabs around
                        // it, then the next
                        // component's digits
                        // — never mixed with comma,
                        // plus, semicolon, ampersand,
                        // pipe, hyphen, slash,
                        // backslash, colon,
                        // underscore, tilde, caret,
                        // asterisk, percent, hash,
                        // at sign, exclamation mark,
                        // question mark, dollar
                        // sign, equals sign,
                        // less-than sign,
                        // greater-than sign,
                        // backtick, single quote,
                        // double quote, open
                        // parenthesis, close
                        // parenthesis, open
                        // bracket, or "and",
                        // so a doubled close
                        // bracket, or one
                        // beside any of those,
                        // leaves a non-digit next
                        // and the separator fails
                        // below.
                        // M19.141: the separator may
                        // instead carry a open
                        // bracket after the
                        // unit, spaces/tabs around
                        // it, then the next
                        // component's digits
                        // — never mixed with comma,
                        // plus, semicolon, ampersand,
                        // pipe, hyphen, slash,
                        // backslash, colon,
                        // underscore, tilde, caret,
                        // asterisk, percent, hash,
                        // at sign, exclamation mark,
                        // question mark, dollar
                        // sign, equals sign,
                        // less-than sign,
                        // greater-than sign,
                        // backtick, single quote,
                        // double quote, open
                        // parenthesis, close
                        // parenthesis, or "and",
                        // so a doubled open
                        // bracket, or one
                        // beside any of those,
                        // leaves a non-digit next
                        // and the separator fails
                        // below.
                        // M19.137: the separator may
                        // instead carry a single
                        // quote after the unit,
                        // spaces/tabs around it, then
                        // the next component's digits
                        // — never mixed with comma,
                        // plus, semicolon, ampersand,
                        // pipe, hyphen, slash,
                        // backslash, colon,
                        // underscore, tilde, caret,
                        // asterisk, percent, hash,
                        // at sign, exclamation mark,
                        // question mark, dollar
                        // sign, equals sign,
                        // less-than sign,
                        // greater-than sign,
                        // backtick, or "and", so a
                        // doubled single quote, or
                        // one beside any of those,
                        // leaves a non-digit next and
                        // the separator fails below.
                        // M19.136: the separator may
                        // instead carry a backtick
                        // after the unit,
                        // spaces/tabs around it, then
                        // the next component's digits
                        // — never mixed with comma,
                        // plus, semicolon, ampersand,
                        // pipe, hyphen, slash,
                        // backslash, colon,
                        // underscore, tilde, caret,
                        // asterisk, percent, hash,
                        // at sign, exclamation mark,
                        // question mark, dollar
                        // sign, equals sign,
                        // less-than sign,
                        // greater-than sign, or
                        // "and", so a doubled
                        // backtick, or one beside
                        // any of those, leaves a
                        // non-digit next and the
                        // separator fails below.
                        // M19.135: the separator may
                        // instead carry a greater-than
                        // sign after the unit,
                        // spaces/tabs around it, then
                        // the next component's digits
                        // — never mixed with comma,
                        // plus, semicolon, ampersand,
                        // pipe, hyphen, slash,
                        // backslash, colon,
                        // underscore, tilde, caret,
                        // asterisk, percent, hash,
                        // at sign, exclamation mark,
                        // question mark, dollar
                        // sign, equals sign,
                        // less-than sign, or
                        // "and", so a doubled
                        // greater-than sign, or one
                        // beside any of those,
                        // leaves a non-digit next and
                        // the separator fails below.
                        // M19.134: the separator may
                        // instead carry a less-than
                        // sign after the unit,
                        // spaces/tabs around it, then
                        // the next component's digits
                        // — never mixed with comma,
                        // plus, semicolon, ampersand,
                        // pipe, hyphen, slash,
                        // backslash, colon,
                        // underscore, tilde, caret,
                        // asterisk, percent, hash,
                        // at sign, exclamation mark,
                        // question mark, dollar
                        // sign, equals sign, or
                        // "and", so a doubled
                        // less-than sign, or one
                        // beside any of those,
                        // leaves a non-digit next and
                        // the separator fails below.
                        // M19.133: the separator may
                        // instead carry an equals
                        // sign after the unit,
                        // spaces/tabs around it, then
                        // the next component's digits
                        // — never mixed with comma,
                        // plus, semicolon, ampersand,
                        // pipe, hyphen, slash,
                        // backslash, colon,
                        // underscore, tilde, caret,
                        // asterisk, percent, hash,
                        // at sign, exclamation mark,
                        // question mark, dollar
                        // sign, or "and", so a
                        // doubled equals sign,
                        // or one beside any of those,
                        // leaves a non-digit next and
                        // the separator fails below.
                        // M19.130: the separator may
                        // instead carry an exclamation
                        // mark after the unit,
                        // spaces/tabs around it, then
                        // the next component's digits
                        // — never mixed with comma,
                        // plus, semicolon, ampersand,
                        // pipe, hyphen, slash,
                        // backslash, colon,
                        // underscore, tilde, caret,
                        // asterisk, percent, hash,
                        // at sign, or "and", so a
                        // doubled exclamation mark,
                        // or one beside any of those,
                        // leaves a non-digit next and
                        // the separator fails below.
                        // M19.128: the separator may
                        // instead carry a hash sign
                        // after the unit, spaces/tabs
                        // around it, then the next
                        // component's digits — never
                        // mixed with comma, plus,
                        // semicolon, ampersand, pipe,
                        // hyphen, slash, backslash,
                        // colon, underscore, tilde,
                        // caret, asterisk, percent, or
                        // "and", so a doubled hash
                        // sign, or one beside any of
                        // those, leaves a non-digit
                        // next and the separator fails
                        // below.
                        // M19.127: the separator may
                        // instead carry a percent sign
                        // after the unit, spaces/tabs
                        // around it, then the next
                        // component's digits — never
                        // mixed with comma, plus,
                        // semicolon, ampersand, pipe,
                        // hyphen, slash, backslash,
                        // colon, underscore, tilde,
                        // caret, asterisk, or "and",
                        // so a doubled percent sign, or
                        // one beside any of those,
                        // leaves a non-digit next and
                        // the separator fails below.
                        if (k < end &&
                            (value[k] == ' ' ||
                             value[k] == '\t' ||
                             value[k] == ',' ||
                             value[k] == '+' ||
                             value[k] == ';' ||
                             value[k] == '&' ||
                             value[k] == '|' ||
                             value[k] == '-' ||
                             value[k] == '/' ||
                             value[k] == '\\' ||
                             value[k] == ':' ||
                             value[k] == '_' ||
                             value[k] == '~' ||
                             value[k] == '^' ||
                             value[k] == '*' ||
                             value[k] == '%' ||
                             value[k] == '#' ||
                             value[k] == '@' ||
                             value[k] == '!' ||
                             value[k] == '?' ||
                             value[k] == '$' ||
                             value[k] == '=' ||
                             value[k] == '<' ||
                             value[k] == '>' ||
                             value[k] == '`' ||
                             value[k] == '\'' ||
                             value[k] == '"' ||
                             value[k] == '(' ||
                             value[k] == ')' ||
                             value[k] == '[' ||
                             value[k] == ']' ||
                             value[k] == '{' ||
                             value[k] == '}' ||
                             value[k] == '.')) {
                            bool spaced = false;
                            bool plus = false;
                            bool semicolon = false;
                            bool ampersand = false;
                            bool pipe = false;
                            bool hyphen = false;
                            bool slash = false;
                            bool backslash = false;
                            bool colon = false;
                            bool underscore = false;
                            bool tilde = false;
                            bool caret = false;
                            bool asterisk = false;
                            bool percent = false;
                            bool hash = false;
                            bool at_sign = false;
                            bool exclamation = false;
                            bool question = false;
                            bool dollar_sign = false;
                            bool equals_sign = false;
                            bool less_than_sign = false;
                            bool greater_than_sign = false;
                            bool backtick = false;
                            bool single_quote = false;
                            bool double_quote = false;
                            bool open_paren = false;
                            bool close_paren = false;
                            bool open_bracket = false;
                            bool close_bracket = false;
                            bool open_brace = false;
                            bool close_brace = false;
                            bool period = false;
                            while (k < end &&
                                   (value[k] == ' ' ||
                                    value[k] == '\t')) {
                                spaced = true;
                                ++k;
                            }
                            if (k < end &&
                                value[k] == ',') {
                                ++k;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '+') {
                                ++k;
                                plus = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           ';') {
                                ++k;
                                semicolon = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '&') {
                                ++k;
                                ampersand = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '|') {
                                ++k;
                                pipe = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '-') {
                                ++k;
                                hyphen = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '/') {
                                ++k;
                                slash = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '\\') {
                                ++k;
                                backslash = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           ':') {
                                ++k;
                                colon = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '_') {
                                ++k;
                                underscore = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '~') {
                                ++k;
                                tilde = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '^') {
                                ++k;
                                caret = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '*') {
                                ++k;
                                asterisk = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '%') {
                                ++k;
                                percent = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '#') {
                                ++k;
                                hash = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '@') {
                                ++k;
                                at_sign = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '!') {
                                ++k;
                                exclamation = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '?') {
                                ++k;
                                question = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '$') {
                                ++k;
                                dollar_sign = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '=') {
                                ++k;
                                equals_sign = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '<') {
                                ++k;
                                less_than_sign = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '>') {
                                ++k;
                                greater_than_sign = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '`') {
                                ++k;
                                backtick = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '\'') {
                                ++k;
                                single_quote = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '"') {
                                ++k;
                                double_quote = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '(') {
                                ++k;
                                open_paren = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           ')') {
                                ++k;
                                close_paren = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '[') {
                                ++k;
                                open_bracket = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           ']') {
                                ++k;
                                close_bracket = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '{') {
                                ++k;
                                open_brace = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '}') {
                                ++k;
                                close_brace = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            } else if (k < end &&
                                       value[k] ==
                                           '.') {
                                ++k;
                                period = true;
                                spaced = false;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t')) {
                                    spaced = true;
                                    ++k;
                                }
                            }
                            const auto lower_at =
                                [&value](size_t at) {
                                    char c = value[at];
                                    if (c >= 'A' &&
                                        c <= 'Z')
                                        c = static_cast<
                                            char>(
                                            c - 'A' +
                                            'a');
                                    return c;
                                };
                            if (!plus && !semicolon &&
                                !ampersand && !pipe &&
                                !hyphen && !slash &&
                                !backslash && !colon &&
                                !underscore && !tilde &&
                                !caret && !asterisk &&
                                !percent && !hash &&
                                !at_sign &&
                                !exclamation &&
                                !question &&
                                !dollar_sign &&
                                !equals_sign &&
                                !less_than_sign &&
                                !greater_than_sign &&
                                !backtick &&
                                !single_quote &&
                                !double_quote &&
                                !open_paren &&
                                !close_paren &&
                                !open_bracket &&
                                !close_bracket &&
                                !open_brace &&
                                !close_brace &&
                                !period &&
                                spaced &&
                                k + 3 < end &&
                                lower_at(k) == 'a' &&
                                lower_at(k + 1) ==
                                    'n' &&
                                lower_at(k + 2) ==
                                    'd' &&
                                (value[k + 3] ==
                                     ' ' ||
                                 value[k + 3] ==
                                     '\t')) {
                                k += 3;
                                while (k < end &&
                                       (value[k] ==
                                            ' ' ||
                                        value[k] ==
                                            '\t'))
                                    ++k;
                            }
                            // M19.146/M19.147: the
                            // next component may open
                            // with a word number
                            // instead of digits ("1
                            // minute and a second",
                            // "one minute and ten
                            // seconds"); anything else
                            // non-digit fails here.
                            if (k >= end ||
                                ((value[k] < '0' ||
                                  value[k] > '9') &&
                                 word_number_at(k)
                                         .first == 0)) {
                                compound = false;
                                break;
                            }
                        }
                    }
                    if (compound && k == end &&
                        components > 0) {
                        const bool minutes_flag =
                            std::string(units[0]) ==
                            "minutes";
                        const bool seconds_flag =
                            std::string(units[0]) ==
                            "seconds";
                        if (!minutes_flag &&
                            !seconds_flag)
                            return false;
                        // A lone own-unit suffix, and a
                        // lone seconds suffix on the
                        // minutes flag, keep the
                        // M19.79 parse below.
                        // M19.146/M19.147: a word
                        // component converts here even
                        // when lone and own-unit ("a
                        // minute", "two minutes" on
                        // the minutes flag); the parse
                        // below has no word form.
                        const bool lone_own =
                            !word_used &&
                            components == 1 &&
                            ((minutes_flag &&
                              (last_order == 4 ||
                               last_order == 5)) ||
                             (seconds_flag &&
                              last_order == 5));
                        if (!lone_own) {
                            const uint64_t
                                cap_milli_seconds =
                                    static_cast<uint64_t>(
                                        cap) *
                                    (minutes_flag
                                         ? 60000
                                         : 1000);
                            if (total_milli_seconds >
                                cap_milli_seconds) {
                                parsed =
                                    (static_cast<
                                         uint64_t>(cap) +
                                     1) *
                                    1000;
                                return true;
                            }
                            if (minutes_flag) {
                                if (total_milli_seconds %
                                        60 !=
                                    0)
                                    return false;
                                parsed =
                                    total_milli_seconds /
                                    60;
                            } else {
                                parsed =
                                    total_milli_seconds;
                            }
                            return true;
                        }
                    }
                }
            }
            size_t probe = start;
            if (value[probe] == '+') ++probe;
            const bool hex_count =
                probe + 2 <= end && value[probe] == '0' &&
                (value[probe + 1] == 'x' ||
                 value[probe + 1] == 'X');
            const bool binary_count =
                probe + 2 <= end && value[probe] == '0' &&
                (value[probe + 1] == 'b' ||
                 value[probe + 1] == 'B');
            const bool octal_count =
                probe + 2 <= end && value[probe] == '0' &&
                (value[probe + 1] == 'o' ||
                 value[probe + 1] == 'O');
            const bool decimal_count =
                probe + 2 <= end && value[probe] == '0' &&
                (value[probe + 1] == 'd' ||
                 value[probe + 1] == 'D');
            const int radix = hex_count ? 16
                              : binary_count ? 2
                              : octal_count ? 8
                              : decimal_count ? 10 : 0;
            for (size_t u = 0; u < unit_count; ++u) {
                const std::string unit = units[u];
                // In a hex count a trailing "f" is a
                // hex digit, not the frames unit,
                // unless a space separates it.
                if (hex_count && unit == "f" &&
                    !(end - start > 2 &&
                      (value[end - 2] == ' ' ||
                       value[end - 2] == '\t')))
                    continue;
                if (end - start <= unit.size()) continue;
                bool match = true;
                for (size_t k = 0; k < unit.size(); ++k) {
                    char c = value[end - unit.size() + k];
                    if (c >= 'A' && c <= 'Z')
                        c = static_cast<char>(c - 'A' + 'a');
                    if (c != unit[k]) {
                        match = false;
                        break;
                    }
                }
                if (match) {
                    end -= unit.size();
                    while (end > start &&
                           (value[end - 1] == ' ' ||
                            value[end - 1] == '\t'))
                        --end;
                    break;
                }
            }
            if (value[start] == '+') {
                if (start + 1 >= end ||
                    value[start + 1] < '0' ||
                    value[start + 1] > '9')
                    return false;
                ++start;
            }
            if (radix != 0) {
                size_t k = start + 2;
                uint64_t radix_value = 0;
                bool any_radix_digit = false;
                bool last_underscore = false;
                for (; k < end; ++k) {
                    const char c = value[k];
                    if (c == '_') {
                        if (!any_radix_digit || last_underscore)
                            return false;
                        last_underscore = true;
                        continue;
                    }
                    int digit = -1;
                    if (c >= '0' && c <= '9')
                        digit = c - '0';
                    else if (c >= 'a' && c <= 'f')
                        digit = c - 'a' + 10;
                    else if (c >= 'A' && c <= 'F')
                        digit = c - 'A' + 10;
                    if (digit < 0 || digit >= radix)
                        return false;
                    any_radix_digit = true;
                    last_underscore = false;
                    if (radix_value <= cap)
                        radix_value =
                            radix_value *
                                static_cast<uint64_t>(radix) +
                            static_cast<uint64_t>(digit);
                }
                if (!any_radix_digit || last_underscore)
                    return false;
                parsed = radix_value > cap
                    ? (static_cast<uint64_t>(cap) + 1) * 1000
                    : radix_value * 1000;
                return true;
            }
            if (end > start && value[end - 1] == '%') {
                const size_t pct_end = end - 1;
                if (pct_end <= start) return false;
                char separator = '\0';
                size_t group = 0;
                bool grouped = false;
                bool any_digit = false;
                std::string digits;
                size_t k = start;
                for (; k < pct_end; ++k) {
                    const char c = value[k];
                    if (c >= '0' && c <= '9') {
                        ++group;
                        any_digit = true;
                        digits += c;
                        continue;
                    }
                    if (c == '.') break;
                    if (c != ',' && c != '_')
                        return false;
                    if (separator == '\0')
                        separator = c;
                    else if (c != separator)
                        return false;
                    if (!grouped ? (group < 1 || group > 3)
                                 : group != 3)
                        return false;
                    grouped = true;
                    group = 0;
                }
                if (!any_digit || (grouped && group != 3))
                    return false;
                std::string frac_digits;
                if (k < pct_end && value[k] == '.') {
                    ++k;
                    for (; k < pct_end; ++k) {
                        const char c = value[k];
                        if (c < '0' || c > '9')
                            return false;
                        frac_digits += c;
                    }
                    if (frac_digits.empty() ||
                        frac_digits.size() > 3)
                        return false;
                }
                if (k < pct_end) return false;
                while (frac_digits.size() < 3)
                    frac_digits += '0';
                std::string percent_milli =
                    digits + frac_digits;
                const size_t first =
                    percent_milli.find_first_not_of('0');
                if (first == std::string::npos) {
                    parsed = 0;
                    return true;
                }
                percent_milli =
                    percent_milli.substr(first);
                // Past 100.000% is over the cap by
                // definition; naming it here keeps a
                // huge literal from overflowing.
                if (percent_milli.size() > 6 ||
                    (percent_milli.size() == 6 &&
                     percent_milli > "100000")) {
                    parsed =
                        (static_cast<uint64_t>(cap) + 1) *
                        1000;
                    return true;
                }
                uint64_t percent_value = 0;
                for (char c : percent_milli)
                    percent_value = percent_value * 10 +
                        static_cast<uint64_t>(c - '0');
                // Thousandths are cap * percent / 100
                // with percent in thousandths, so the
                // division must come out exact.
                const uint64_t scaled =
                    percent_value *
                    static_cast<uint64_t>(cap);
                if (scaled % 100 != 0) return false;
                parsed = scaled / 100;
                return true;
            }
            if (value.find(':', start) < end) {
                // Clock form is a duration only: the
                // frames flag never guesses it as time.
                const bool minutes_flag =
                    std::string(units[0]) == "minutes";
                if (!minutes_flag &&
                    std::string(units[0]) != "seconds")
                    return false;
                const size_t colon = value.find(':', start);
                if (colon == start || colon + 1 >= end)
                    return false;
                const size_t colon2 =
                    value.find(':', colon + 1);
                const bool has_hours =
                    colon2 < end;
                const size_t colon3 =
                    has_hours
                        ? value.find(':', colon2 + 1)
                        : std::string::npos;
                const bool has_days =
                    colon3 < end;
                const size_t colon4 =
                    has_days
                        ? value.find(':', colon3 + 1)
                        : std::string::npos;
                const bool has_weeks =
                    colon4 < end;
                const size_t colon5 =
                    has_weeks
                        ? value.find(':', colon4 + 1)
                        : std::string::npos;
                const bool has_fortnights =
                    colon5 < end;
                if (has_fortnights &&
                    value.find(':', colon5 + 1) < end)
                    return false;
                uint64_t clock_lead = 0;
                for (size_t k = start; k < colon; ++k) {
                    const char c = value[k];
                    if (c < '0' || c > '9') return false;
                    if (clock_lead <= 10000)
                        clock_lead =
                            clock_lead * 10 +
                            static_cast<uint64_t>(c - '0');
                }
                uint64_t clock_weeks = 0;
                uint64_t clock_days = 0;
                uint64_t clock_hours = 0;
                uint64_t clock_minutes = clock_lead;
                size_t k = colon + 1;
                const auto clock_field =
                    [&value](size_t pos, size_t field_end,
                             uint64_t limit,
                             uint64_t& field) {
                        // Exactly two digits, at most
                        // the field's limit (1 week, 6
                        // days, 23 hours, 59
                        // minutes/seconds).
                        if (field_end != pos + 2 ||
                            value[pos] < '0' ||
                            value[pos] > '9' ||
                            value[pos + 1] < '0' ||
                            value[pos + 1] > '9')
                            return false;
                        field =
                            static_cast<uint64_t>(
                                value[pos] - '0') *
                                10 +
                            static_cast<uint64_t>(
                                value[pos + 1] - '0');
                        return field <= limit;
                    };
                if (has_fortnights) {
                    // F:WW:DD:HH:MM:SS — weeks
                    // exactly two digits 00-01, days
                    // exactly two digits 00-06, hours
                    // exactly two digits 00-23, then
                    // minutes exactly two digits
                    // 00-59.
                    if (!clock_field(k, colon2, 1,
                                     clock_weeks))
                        return false;
                    k = colon2 + 1;
                    if (!clock_field(k, colon3, 6,
                                     clock_days))
                        return false;
                    k = colon3 + 1;
                    if (!clock_field(k, colon4, 23,
                                     clock_hours))
                        return false;
                    k = colon4 + 1;
                    if (!clock_field(k, colon5, 59,
                                     clock_minutes))
                        return false;
                    k = colon5 + 1;
                } else if (has_weeks) {
                    // W:DD:HH:MM:SS — days exactly
                    // two digits 00-06, hours exactly
                    // two digits 00-23, then minutes
                    // exactly two digits 00-59.
                    if (!clock_field(k, colon2, 6,
                                     clock_days))
                        return false;
                    k = colon2 + 1;
                    if (!clock_field(k, colon3, 23,
                                     clock_hours))
                        return false;
                    k = colon3 + 1;
                    if (!clock_field(k, colon4, 59,
                                     clock_minutes))
                        return false;
                    k = colon4 + 1;
                } else if (has_days) {
                    // D:HH:MM:SS — hours exactly two
                    // digits 00-23, then minutes
                    // exactly two digits 00-59.
                    if (!clock_field(k, colon2, 23,
                                     clock_hours))
                        return false;
                    k = colon2 + 1;
                    if (!clock_field(k, colon3, 59,
                                     clock_minutes))
                        return false;
                    k = colon3 + 1;
                } else if (has_hours) {
                    // H:MM:SS — minutes exactly two
                    // digits 00-59 before second colon.
                    if (!clock_field(k, colon2, 59,
                                     clock_minutes))
                        return false;
                    k = colon2 + 1;
                }
                if (k + 2 > end ||
                    value[k] < '0' || value[k] > '9' ||
                    value[k + 1] < '0' ||
                    value[k + 1] > '9')
                    return false;
                const uint64_t clock_seconds =
                    static_cast<uint64_t>(value[k] - '0') *
                        10 +
                    static_cast<uint64_t>(value[k + 1] - '0');
                if (clock_seconds > 59) return false;
                k += 2;
                std::string frac_digits;
                if (k < end && value[k] == '.') {
                    ++k;
                    for (; k < end; ++k) {
                        const char c = value[k];
                        if (c < '0' || c > '9')
                            return false;
                        frac_digits += c;
                    }
                    if (frac_digits.empty() ||
                        frac_digits.size() > 3)
                        return false;
                }
                if (k < end) return false;
                while (frac_digits.size() < 3)
                    frac_digits += '0';
                uint64_t frac_milli = 0;
                for (char c : frac_digits)
                    frac_milli = frac_milli * 10 +
                        static_cast<uint64_t>(c - '0');
                const uint64_t total_milli_seconds =
                    ((has_fortnights
                          ? clock_lead * 1209600 +
                                clock_weeks * 604800 +
                                clock_days * 86400 +
                                clock_hours * 3600
                          : has_weeks
                                ? clock_lead * 604800 +
                                      clock_days * 86400 +
                                      clock_hours * 3600
                                : has_days
                                      ? clock_lead * 86400 +
                                            clock_hours * 3600
                                      : has_hours
                                            ? clock_lead * 3600
                                            : 0) +
                     clock_minutes * 60 + clock_seconds) *
                        1000 +
                    frac_milli;
                const uint64_t cap_milli_seconds =
                    static_cast<uint64_t>(cap) *
                    (minutes_flag ? 60000 : 1000);
                if (total_milli_seconds >
                    cap_milli_seconds) {
                    parsed =
                        (static_cast<uint64_t>(cap) + 1) *
                        1000;
                    return true;
                }
                if (minutes_flag) {
                    if (total_milli_seconds % 60 != 0)
                        return false;
                    parsed = total_milli_seconds / 60;
                } else {
                    parsed = total_milli_seconds;
                }
                return true;
            }
            if (value.find('/', start) < end) {
                const size_t slash = value.find('/', start);
                if (slash == start || slash + 1 >= end ||
                    value.find('/', slash + 1) < end)
                    return false;
                const std::string numerator =
                    value.substr(start, slash - start);
                std::string denominator =
                    value.substr(slash + 1, end - slash - 1);
                for (char c : numerator)
                    if (c < '0' || c > '9') return false;
                for (char c : denominator)
                    if (c < '0' || c > '9') return false;
                const size_t denom_first =
                    denominator.find_first_not_of('0');
                if (denom_first == std::string::npos)
                    return false;
                denominator =
                    denominator.substr(denom_first);
                if (numerator.find_first_not_of('0') ==
                    std::string::npos) {
                    parsed = 0;
                    return true;
                }
                // Thousandths are numerator*1000 /
                // denominator, divided on the digit
                // strings so no length overflows: a
                // remainder means the ratio is not
                // exact to a thousandth.
                const std::string scaled = numerator + "000";
                const auto at_least =
                    [](const std::string& a,
                       const std::string& b) {
                        return a.size() != b.size()
                            ? a.size() > b.size()
                            : a >= b;
                    };
                std::string quotient;
                std::string remainder;
                for (char c : scaled) {
                    remainder += c;
                    const size_t first =
                        remainder.find_first_not_of('0');
                    remainder = first == std::string::npos
                        ? std::string()
                        : remainder.substr(first);
                    int digit = 0;
                    while (!remainder.empty() &&
                           at_least(remainder, denominator)) {
                        std::string diff = remainder;
                        int borrow = 0;
                        for (size_t t = 0;
                             t < diff.size(); ++t) {
                            const size_t i =
                                diff.size() - 1 - t;
                            const int sub =
                                t < denominator.size()
                                    ? denominator
                                              [denominator
                                                   .size() -
                                               1 - t] -
                                          '0'
                                    : 0;
                            int d = diff[i] - '0' - sub -
                                    borrow;
                            borrow = d < 0 ? 1 : 0;
                            if (d < 0) d += 10;
                            diff[i] =
                                static_cast<char>('0' + d);
                        }
                        const size_t diff_first =
                            diff.find_first_not_of('0');
                        remainder =
                            diff_first == std::string::npos
                                ? std::string()
                                : diff.substr(diff_first);
                        ++digit;
                    }
                    quotient +=
                        static_cast<char>('0' + digit);
                }
                if (!remainder.empty()) return false;
                const size_t quotient_first =
                    quotient.find_first_not_of('0');
                quotient =
                    quotient_first == std::string::npos
                        ? "0"
                        : quotient.substr(quotient_first);
                const std::string cap_thousandths =
                    std::to_string(
                        static_cast<uint64_t>(cap) * 1000);
                if (quotient.size() >
                        cap_thousandths.size() ||
                    (quotient.size() ==
                         cap_thousandths.size() &&
                     quotient > cap_thousandths)) {
                    parsed =
                        (static_cast<uint64_t>(cap) + 1) *
                        1000;
                    return true;
                }
                parsed = 0;
                for (char c : quotient)
                    parsed = parsed * 10 +
                             static_cast<uint64_t>(c - '0');
                return true;
            }
            char separator = '\0';
            size_t group = 0;
            bool grouped = false;
            bool any_digit = false;
            std::string digits;
            size_t k = start;
            for (; k < end; ++k) {
                const char c = value[k];
                if (c >= '0' && c <= '9') {
                    ++group;
                    any_digit = true;
                    digits += c;
                    continue;
                }
                if (c == '.' || c == 'e' || c == 'E')
                    break;
                if (c != ',' && c != '_') return false;
                if (separator == '\0')
                    separator = c;
                else if (c != separator)
                    return false;
                if (!grouped ? (group < 1 || group > 3)
                             : group != 3)
                    return false;
                grouped = true;
                group = 0;
            }
            if (!any_digit || (grouped && group != 3))
                return false;
            // Fraction: 1-3 digits, then the exponent
            // or the end.
            std::string frac_digits;
            if (k < end && value[k] == '.') {
                ++k;
                for (; k < end; ++k) {
                    const char c = value[k];
                    if (c == 'e' || c == 'E') break;
                    if (c < '0' || c > '9')
                        return false;
                    frac_digits += c;
                }
                if (frac_digits.empty() ||
                    frac_digits.size() > 3)
                    return false;
            }
            // Exponent: e/E, an optional sign, and at
            // least one digit, then the end. The
            // magnitude saturates far past any cap so
            // a huge literal cannot overflow.
            long exponent = 0;
            if (k < end &&
                (value[k] == 'e' || value[k] == 'E')) {
                ++k;
                bool negative = false;
                if (k < end &&
                    (value[k] == '+' || value[k] == '-')) {
                    negative = value[k] == '-';
                    ++k;
                }
                if (k >= end) return false;
                for (; k < end; ++k) {
                    const char c = value[k];
                    if (c < '0' || c > '9')
                        return false;
                    if (exponent < 100000)
                        exponent = exponent * 10 +
                                   (c - '0');
                }
                if (negative) exponent = -exponent;
            }
            if (k < end) return false;
            // Thousandths of the unit are the mantissa
            // digits shifted by exponent - fraction
            // digits + 3 places, exactly: a negative
            // shift must divide out in trailing zeros,
            // never round. Past the cap the caller
            // only needs a whole-unit over-cap value,
            // so saturate there instead of overflowing.
            std::string mantissa = digits + frac_digits;
            const size_t first =
                mantissa.find_first_not_of('0');
            if (first == std::string::npos) {
                parsed = 0;
                return true;
            }
            mantissa = mantissa.substr(first);
            const long shift =
                exponent -
                static_cast<long>(frac_digits.size()) + 3;
            const uint64_t cap_thousandths =
                static_cast<uint64_t>(cap) * 1000;
            const size_t cap_len =
                std::to_string(cap_thousandths).size();
            std::string result;
            if (shift >= 0) {
                if (mantissa.size() +
                        static_cast<size_t>(shift) >
                    cap_len) {
                    parsed = cap_thousandths + 1000;
                    return true;
                }
                result = mantissa +
                         std::string(
                             static_cast<size_t>(shift),
                             '0');
            } else {
                const size_t need =
                    static_cast<size_t>(-shift);
                if (need >= mantissa.size())
                    return false;
                for (size_t t = mantissa.size() - need;
                     t < mantissa.size(); ++t)
                    if (mantissa[t] != '0') return false;
                result =
                    mantissa.substr(0, mantissa.size() - need);
                if (result.size() > cap_len) {
                    parsed = cap_thousandths + 1000;
                    return true;
                }
            }
            parsed = 0;
            for (char c : result)
                parsed = parsed * 10 +
                         static_cast<uint64_t>(c - '0');
            return true;
        };
    for (size_t i = 0; i < args.size(); ++i) {
        std::string arg = normalize_underscore(
            normalize_single_dash(
                normalize_slash(args[i])));
        if (arg.rfind("--", 0) == 0) {
            // M19.73: the colon form of a value flag
            // ("--vr-frames:60") is the same flag as the
            // equals form — the other separator Windows
            // programs accept, and the one a hardware-run
            // invocation typed natively after the slash
            // form (M19.72) must not fall back to the
            // probe run over. Only a name that is a known
            // flag, a prefix of one, or a case-mangling of
            // one converts ("--VR:60" becomes "--VR=60"
            // and stays unknown with its suggestion); a
            // colon after an "=" is part of the value and
            // stays a bad count, and a bare colon word
            // ("12:30") never reaches here and keeps its
            // positional error. Conversion precedes
            // abbreviation expansion and dispatch, so
            // duplicates, conflicts, precedence, the
            // ambiguous prefix error, and the
            // takes-no-value error ("--vr:true") all see
            // the full spelling.
            const size_t colon = arg.find(':');
            const size_t eq = arg.find('=');
            if (colon != std::string::npos && colon > 2 &&
                (eq == std::string::npos || colon < eq)) {
                std::string lowered =
                    arg.substr(0, colon);
                for (char& c : lowered)
                    if (c >= 'A' && c <= 'Z')
                        c = static_cast<char>(c - 'A' +
                                              'a');
                for (const char* known_c :
                     kKnownVrRunFlags) {
                    const std::string known = known_c;
                    if (lowered == known ||
                        (known.size() > lowered.size() &&
                         known.rfind(lowered, 0) == 0)) {
                        arg[colon] = '=';
                        break;
                    }
                }
            }
        }
        if (arg != "--" && arg.rfind("--", 0) == 0 &&
            arg.size() > 2) {
            // M19.67: a long flag may be abbreviated to an
            // unambiguous prefix ("--vr-f=60" is
            // "--vr-frames=60", "--hel" is "--help") — the
            // conventional long-option form a hardware-run
            // script typed short must not fall back to the
            // probe run. An exact flag always wins ("--vr"
            // is itself, not an abbreviation); a prefix of
            // several flags ("--vr-", "--v") is a named
            // ambiguous error with probe fallback, never a
            // guess. Case still matters: "--VR-F" matches
            // nothing and stays unknown. Expansion happens
            // before dispatch, so duplicates, conflicts,
            // help/version precedence, and the takes-no-
            // value error all see the full spelling.
            const size_t eq = arg.find('=');
            const std::string name = arg.substr(0, eq);
            bool exact = false;
            size_t matches = 0;
            std::string only;
            std::string candidates;
            for (const char* known_c : kKnownVrRunFlags) {
                const std::string known = known_c;
                if (name == known) exact = true;
                if (known.size() > name.size() &&
                    known.rfind(name, 0) == 0) {
                    ++matches;
                    only = known;
                    if (!candidates.empty())
                        candidates += ", ";
                    candidates += "'" + known + "'";
                }
            }
            if (!exact && matches > 0) {
                if (matches > 1)
                    return fail(
                        "ambiguous argument '" + name +
                        "' (could be " + candidates + ")");
                arg = only +
                      (eq == std::string::npos
                           ? std::string()
                           : arg.substr(eq));
            }
        }
        if (arg == "--") {
            // M19.61: end of options — wrappers and
            // launchers commonly pass a bare "--"; every
            // argument after it is ignored, never parsed
            // as an option (so "-- --vr" is a probe run).
            break;
        } else if (arg == "--help" || arg == "-h") {
            if (saw_help)
                return fail("duplicate argument '--help'");
            saw_help = true;
        } else if (arg == "--version" || arg == "-V") {
            if (saw_version)
                return fail(
                    "duplicate argument '--version'");
            saw_version = true;
        } else if (arg == "--probe") {
            // M19.58: explicit probe — a hardware-run script
            // can name the short run instead of relying on
            // no arguments meaning it.
            if (saw_probe)
                return fail(
                    "duplicate argument '--probe'");
            saw_probe = true;
        } else if (arg == "--vr") {
            if (saw_vr)
                return fail("duplicate argument '--vr'");
            saw_vr = true;
        } else if (arg == "--vr-frames" ||
                   arg.rfind("--vr-frames=", 0) == 0) {
            // M19.57: the equals form is the same flag —
            // a hardware-run invocation typed the common
            // way must not fall back to the probe run.
            if (saw_frames)
                return fail(
                    "duplicate argument '--vr-frames'");
            saw_frames = true;
            std::string value;
            if (arg == "--vr-frames") {
                if (i + 1 >= args.size())
                    return fail(
                        "argument '--vr-frames' needs a "
                        "frame count (1.." +
                        std::to_string(
                            kSustainedVrMaxFrames) +
                        ")");
                if (option_like(args[i + 1]))
                    return fail(
                        "argument '--vr-frames' needs a "
                        "frame count (1.." +
                        std::to_string(kSustainedVrMaxFrames) +
                        "), got '" + args[i + 1] +
                        "' instead");
                value = args[++i];
            } else {
                value = arg.substr(
                    std::string("--vr-frames=").size());
            }
            uint64_t parsed = 0;
            const bool numeric = parse_count(
                value, kSustainedVrMaxFrames, parsed,
                kFrameUnits,
                sizeof(kFrameUnits) / sizeof(kFrameUnits[0]));
            if (!numeric || parsed % 1000 != 0)
                return fail(
                    "argument '--vr-frames' value '" + value +
                    "' is not a frame count (1.." +
                    std::to_string(kSustainedVrMaxFrames) +
                    ")");
            if (parsed == 0)
                return fail(
                    "argument '--vr-frames' value '" + value +
                    "' is zero frames — nothing to run");
            if (parsed >
                static_cast<uint64_t>(kSustainedVrMaxFrames) * 1000)
                return fail(
                    "argument '--vr-frames' value '" + value +
                    "' exceeds the sustained-run cap of " +
                    std::to_string(kSustainedVrMaxFrames) +
                    " frames");
            explicit_frames =
                static_cast<uint32_t>(parsed / 1000);
        } else if (arg == "--vr-seconds" ||
                   arg.rfind("--vr-seconds=", 0) == 0) {
            // M19.59: duration form of the explicit count —
            // a hardware-run script asks for minutes, not
            // frame arithmetic. Equals form is the same
            // flag, duplicates counted across both forms.
            if (saw_seconds)
                return fail(
                    "duplicate argument '--vr-seconds'");
            saw_seconds = true;
            std::string value;
            if (arg == "--vr-seconds") {
                if (i + 1 >= args.size())
                    return fail(
                        "argument '--vr-seconds' needs a "
                        "second count (1.." +
                        std::to_string(
                            kSustainedVrMaxSeconds) +
                        ")");
                if (option_like(args[i + 1]))
                    return fail(
                        "argument '--vr-seconds' needs a "
                        "second count (1.." +
                        std::to_string(kSustainedVrMaxSeconds) +
                        "), got '" + args[i + 1] +
                        "' instead");
                value = args[++i];
            } else {
                value = arg.substr(
                    std::string("--vr-seconds=").size());
            }
            uint64_t parsed = 0;
            const bool numeric =
                parse_count(value, kSustainedVrMaxSeconds,
                            parsed, kSecondUnits,
                            sizeof(kSecondUnits) /
                                sizeof(kSecondUnits[0]));
            if (!numeric ||
                (parsed * kSustainedVrFramesPerSecond) %
                        1000 !=
                    0)
                return fail(
                    "argument '--vr-seconds' value '" +
                    value +
                    "' is not a second count (1.." +
                    std::to_string(
                        kSustainedVrMaxSeconds) +
                    ")");
            if (parsed == 0)
                return fail(
                    "argument '--vr-seconds' value '" +
                    value +
                    "' is zero seconds — nothing to run");
            if (parsed >
                static_cast<uint64_t>(kSustainedVrMaxSeconds) * 1000)
                return fail(
                    "argument '--vr-seconds' value '" +
                    value +
                    "' exceeds the sustained-run cap of " +
                    std::to_string(
                        kSustainedVrMaxSeconds) +
                    " seconds");
            explicit_seconds = parsed / 1000.0;
            explicit_duration_frames =
                static_cast<uint32_t>(
                    parsed * kSustainedVrFramesPerSecond /
                    1000);
        } else if (arg == "--vr-minutes" ||
                   arg.rfind("--vr-minutes=", 0) == 0) {
            // M19.60: minute granularity of the duration
            // form. Equals form is the same flag,
            // duplicates counted across both forms.
            if (saw_minutes)
                return fail(
                    "duplicate argument '--vr-minutes'");
            saw_minutes = true;
            std::string value;
            if (arg == "--vr-minutes") {
                if (i + 1 >= args.size())
                    return fail(
                        "argument '--vr-minutes' needs a "
                        "minute count (1.." +
                        std::to_string(
                            kSustainedVrMaxMinutes) +
                        ")");
                if (option_like(args[i + 1]))
                    return fail(
                        "argument '--vr-minutes' needs a "
                        "minute count (1.." +
                        std::to_string(kSustainedVrMaxMinutes) +
                        "), got '" + args[i + 1] +
                        "' instead");
                value = args[++i];
            } else {
                value = arg.substr(
                    std::string("--vr-minutes=").size());
            }
            uint64_t parsed = 0;
            const bool numeric =
                parse_count(value, kSustainedVrMaxMinutes,
                            parsed, kMinuteUnits,
                            sizeof(kMinuteUnits) /
                                sizeof(kMinuteUnits[0]));
            if (!numeric ||
                (parsed * 60 * kSustainedVrFramesPerSecond) %
                        1000 !=
                    0)
                return fail(
                    "argument '--vr-minutes' value '" +
                    value +
                    "' is not a minute count (1.." +
                    std::to_string(
                        kSustainedVrMaxMinutes) +
                    ")");
            if (parsed == 0)
                return fail(
                    "argument '--vr-minutes' value '" +
                    value +
                    "' is zero minutes — nothing to run");
            if (parsed >
                static_cast<uint64_t>(kSustainedVrMaxMinutes) * 1000)
                return fail(
                    "argument '--vr-minutes' value '" +
                    value +
                    "' exceeds the sustained-run cap of " +
                    std::to_string(
                        kSustainedVrMaxMinutes) +
                    " minutes");
            explicit_minutes = parsed / 1000.0;
            explicit_duration_frames =
                static_cast<uint32_t>(
                    parsed * 60 *
                    kSustainedVrFramesPerSecond / 1000);
        } else if (arg.rfind("--", 0) == 0 &&
                   arg.find('=') != std::string::npos &&
                   (arg.substr(0, arg.find('=')) ==
                        "--help" ||
                    arg.substr(0, arg.find('=')) ==
                        "--version" ||
                    arg.substr(0, arg.find('=')) ==
                        "--probe" ||
                    arg.substr(0, arg.find('=')) ==
                        "--vr")) {
            // M19.65: an equals value on a flag that takes
            // none ("--vr=true", the form value flags
            // accept) is named as such — before this it
            // fell through to unknown-argument and the
            // suggestion logic, stripping the value,
            // answered the nonsense "did you mean '--vr'?"
            // for a flag already spelled right. The flag
            // is not honoured; probe fallback applies.
            const size_t eq = arg.find('=');
            return fail("argument '" + arg.substr(0, eq) +
                        "' takes no value (got '" +
                        arg.substr(eq) + "')");
        } else if (arg.size() > 2 && arg[0] == '-' &&
                   arg[1] != '-') {
            // M19.64: combined short flags — "-hV" is
            // "-h -V", the conventional cluster form.
            // Only h/V exist; any other letter makes the
            // whole argument unknown (never partially
            // honoured), and a letter repeated in the
            // cluster or across forms is the same named
            // duplicate as the long form.
            for (size_t k = 1; k < arg.size(); ++k) {
                if (arg[k] == 'h') {
                    if (saw_help)
                        return fail(
                            "duplicate argument '--help'");
                    saw_help = true;
                } else if (arg[k] == 'V') {
                    if (saw_version)
                        return fail(
                            "duplicate argument "
                            "'--version'");
                    saw_version = true;
                } else {
                    return unknown(arg);
                }
            }
        } else if (arg.empty() || arg == "-" ||
                   arg[0] != '-') {
            // M19.69: a bare word, number, filename, "-",
            // or empty argument is a positional, and this
            // program takes none — name it as such instead
            // of the generic unknown-option error, which
            // sent the reader hunting a flag typo. A bare
            // flag name ("vr", "help") suggests the flag
            // it plainly meant; the suggestion never runs
            // it, and probe fallback applies. (After "--"
            // a positional stays ignored, M19.61; a value
            // consumed by a value flag never reaches here.)
            if (arg.empty())
                return fail(
                    "unexpected empty argument (no "
                    "positional arguments are accepted)");
            std::string suggestion;
            // M19.75: a bare underscore flag name
            // ("vr_frames") suggests the flag too.
            std::string bare = arg;
            for (char& c : bare)
                if (c == '_') c = '-';
            for (const char* known_c :
                 kKnownVrRunFlags)
                if (bare == std::string(known_c).substr(2))
                    suggestion = known_c;
            if (arg == "h") suggestion = "-h";
            if (arg == "V") suggestion = "-V";
            return fail(
                "unexpected argument '" + arg +
                "' (no positional arguments are "
                "accepted" +
                (suggestion.empty()
                     ? std::string()
                     : "; did you mean '" + suggestion +
                           "'?") +
                ")");
        } else {
            return unknown(arg);
        }
    }
    if (saw_frames && saw_seconds && !saw_help &&
        !saw_version) {
        // Two explicit counts: which one bounds the run is
        // ambiguous — name it, never guess.
        return fail(
            "argument '--vr-seconds' cannot combine with "
            "'--vr-frames'");
    }
    if (saw_minutes && (saw_frames || saw_seconds) &&
        !saw_help && !saw_version) {
        return fail(
            "argument '--vr-minutes' cannot combine with "
            "'--vr-frames' / '--vr-seconds'");
    }
    if (saw_probe &&
        (saw_vr || saw_frames || saw_seconds ||
         saw_minutes) &&
        !saw_help && !saw_version) {
        // Explicit probe plus a sustained flag is ambiguous
        // about which run was meant — name it and fall back
        // to the probe run rather than guessing long.
        return fail(
            "argument '--probe' cannot combine with "
            "'--vr' / '--vr-frames' / '--vr-seconds' / "
            "'--vr-minutes'");
    }
    if (saw_help) {
        // Help wins over version and over a sustained flag:
        // asking how to run must never start the run it
        // describes.
        options.help = true;
        options.sustained = false;
        options.frames = kVrRunProbeFrames;
    } else if (saw_version) {
        // Version likewise wins over a sustained flag.
        options.version = true;
        options.sustained = false;
        options.frames = kVrRunProbeFrames;
    } else if (saw_minutes) {
        options.sustained = true;
        options.vr_minutes = explicit_minutes;
        options.frames = explicit_duration_frames;
    } else if (saw_seconds) {
        options.sustained = true;
        options.vr_seconds = explicit_seconds;
        options.frames = explicit_duration_frames;
    } else if (saw_frames) {
        // M19.62: name the source flag in the summary,
        // like the duration forms — a hardware-run log
        // should say which invocation chose the count,
        // including when --vr combined and this won.
        options.sustained = true;
        options.vr_frames = explicit_frames;
        options.frames = explicit_frames;
    } else if (saw_vr) {
        options.sustained = true;
        options.vr = true;
        options.frames = kSustainedVrDefaultFrames;
    } else if (saw_probe) {
        options.probe = true;
        options.frames = kVrRunProbeFrames;
    }
    return options;
}

std::vector<std::string> split_vr_run_command_line(
    const std::wstring& command_line) {
    // M19.70: the wWinMain splitter, pure and
    // harness-pinned (see the header). M19.71: backslash
    // runs follow the Windows CommandLineToArgvW rules
    // instead of being ordinary characters — 2n
    // backslashes before a quote are n literal
    // backslashes and the quote still groups, 2n+1 are
    // n literal backslashes and a literal quote that
    // does not group. Backslashes before anything else
    // (a path, the end of the line) stay literal, all
    // of them. Before this, an escaped quote typed the
    // standard Windows way (\"--vr\") toggled grouping
    // and left stray backslashes in the argument, so
    // the error named a spelling nobody typed.
    std::vector<std::string> args;
    std::string current;
    bool quoted = false;
    bool in_arg = false;
    for (size_t i = 0; i < command_line.size();) {
        const wchar_t c = command_line[i];
        if (!quoted && (c == L' ' || c == L'\t')) {
            if (in_arg) args.push_back(current);
            current.clear();
            in_arg = false;
            ++i;
        } else if (c == L'\\') {
            size_t run = 0;
            while (i + run < command_line.size() &&
                   command_line[i + run] == L'\\')
                ++run;
            const bool before_quote =
                i + run < command_line.size() &&
                command_line[i + run] == L'"';
            in_arg = true;
            if (!before_quote) {
                current.append(run, '\\');
                i += run;
            } else {
                current.append(run / 2, '\\');
                if (run % 2 == 1)
                    current.push_back('"');
                else
                    quoted = !quoted;
                i += run + 1;
            }
        } else if (c == L'"') {
            quoted = !quoted;
            in_arg = true;
            ++i;
        } else {
            in_arg = true;
            current.push_back(
                c >= 0x20 && c < 0x7f
                    ? static_cast<char>(c)
                    : '?');
            ++i;
        }
    }
    if (in_arg) args.push_back(current);
    return args;
}

std::string vr_run_options_summary(
    const VrRunOptions& options) {
    if (options.help && options.error.empty())
        return "VR run: help requested "
               "(no probe or VR run)";
    if (options.version && options.error.empty())
        return "VR run: version requested "
               "(no probe or VR run)";
    // M19.80: fractional durations print as typed
    // (0.5, not 0.500000); whole counts stay whole.
    const auto count_text = [](double count) {
        const uint64_t milli =
            static_cast<uint64_t>(count * 1000 + 0.5);
        std::string text = std::to_string(milli / 1000);
        if (milli % 1000 != 0) {
            std::string frac =
                std::to_string(milli % 1000 + 1000)
                    .substr(1);
            while (!frac.empty() && frac.back() == '0')
                frac.pop_back();
            text += "." + frac;
        }
        return text;
    };
    std::string out =
        std::string("VR run: ") +
        (options.sustained ? "sustained, " : "probe, ") +
        std::to_string(options.frames) + " frames";
    if (!options.error.empty())
        out += " (argument error: " + options.error + ")";
    else if (!options.sustained)
        out += options.probe ? " (--probe)" : " (no --vr)";
    else if (options.vr_minutes > 0)
        out += " (--vr-minutes " +
               count_text(options.vr_minutes) + " at " +
               std::to_string(kSustainedVrFramesPerSecond) +
               " Hz)";
    else if (options.vr_seconds > 0)
        out += " (--vr-seconds " +
               count_text(options.vr_seconds) + " at " +
               std::to_string(kSustainedVrFramesPerSecond) +
               " Hz)";
    else if (options.vr_frames > 0)
        out += " (--vr-frames " +
               std::to_string(options.vr_frames) + ")";
    else if (options.vr)
        out += " (--vr)";
    return out;
}

std::string vr_run_usage_text() {
    return "Usage: linkpoint-oculus [--probe] [--vr] "
           "[--vr-frames N] [--vr-seconds N] "
           "[--vr-minutes N] [--help] "
           "[--version] [--]\n"
           "\n"
           "  (no arguments)  Probe run: startup checks, "
           "then the mirror window.\n"
           "  --probe         The same probe run, "
           "explicitly chosen. Cannot\n"
           "                  combine with --vr / "
           "--vr-frames /\n"
           "                  --vr-seconds / "
           "--vr-minutes.\n"
           "  --vr            Sustained VR run, " +
           std::to_string(kSustainedVrDefaultFrames) +
           " frames.\n"
           "  --vr-frames N   Sustained VR run for N "
           "frames (1.." +
           std::to_string(kSustainedVrMaxFrames) +
           "). May combine with --vr;\n"
           "                  the explicit count wins. "
           "The --vr-frames=N\n"
           "                  form is the same flag.\n"
           "  --vr-seconds N  Sustained VR run for N "
           "seconds at " +
           std::to_string(kSustainedVrFramesPerSecond) +
           " Hz (1.." +
           std::to_string(kSustainedVrMaxSeconds) +
           "),\n"
           "                  converted to frames. May "
           "combine with --vr;\n"
           "                  cannot combine with "
           "--vr-frames. The\n"
           "                  --vr-seconds=N form is the "
           "same flag.\n"
           "  --vr-minutes N  Sustained VR run for N "
           "minutes at " +
           std::to_string(kSustainedVrFramesPerSecond) +
           " Hz (1.." +
           std::to_string(kSustainedVrMaxMinutes) +
           "),\n"
           "                  converted to frames. May "
           "combine with --vr;\n"
           "                  cannot combine with "
           "--vr-frames /\n"
           "                  --vr-seconds. The "
           "--vr-minutes=N form is\n"
           "                  the same flag.\n"
           "  --              End of options: arguments "
           "after it are\n"
           "                  ignored, never parsed as "
           "options.\n"
           "  --help, -h      Print this usage and exit; "
           "no diagnostics, probe,\n"
           "                  DLL load, or VR session "
           "starts. Help wins over --vr.\n"
           "  --version, -V   Print the version and "
           "exit; nothing starts.\n"
           "                  Help wins over --version. "
           "Short flags\n"
           "                  combine: -hV is -h -V.\n"
           "\n"
           "An unknown, duplicate, or invalid argument "
           "is named in the startup\n"
           "log and falls back to the probe run; it "
           "never silently long-runs.\n"
           "An unknown argument close to a known flag "
           "names it (\"did you\n"
           "mean '--vr'?\"); the suggestion never runs "
           "the flag it names.\n"
           "Flags are case-sensitive: \"--VR\" is "
           "unknown (it suggests\n"
           "'--vr'), never a sustained run.\n"
           "Only --vr-frames / --vr-seconds / "
           "--vr-minutes take a value;\n"
           "\"--vr=true\" is a named error (the flag "
           "takes no value), not\n"
           "a sustained run.\n"
           "Long flags may be abbreviated to an "
           "unambiguous prefix:\n"
           "\"--vr-f=60\" is \"--vr-frames=60\" and "
           "\"--hel\" is \"--help\";\n"
           "an ambiguous prefix (\"--vr-\") is a named "
           "error naming the\n"
           "candidates, never a guess.\n"
           "A value flag followed by another option "
           "(\"--vr-frames --help\")\n"
           "is a missing value, named as such; the "
           "option after it is\n"
           "not honoured either.\n"
           "No positional arguments are accepted: a "
           "bare word, number,\n"
           "or filename is named as unexpected (a "
           "bare flag name such\n"
           "as \"vr\" suggests '--vr', never runs "
           "it); after \"--\" it\n"
           "is ignored like everything else.\n"
           "On Windows, double quotes group one "
           "argument on the command\n"
           "line; an empty pair (\"\") is an empty "
           "argument and is named\n"
           "as such. A backslash before a quote "
           "escapes it (\\\" is a\n"
           "literal quote, not grouping), as in "
           "other Windows programs.\n"
           "The Windows slash form of a flag is the "
           "same flag: \"/vr\",\n"
           "\"/vr-frames=60\", and \"/?\" for --help; "
           "\"/VR\" stays\n"
           "unknown, and a slash word that is no "
           "flag stays unexpected.\n"
           "A colon separates a value the Windows "
           "way too: "
           "\"--vr-frames:60\"\n"
           "and \"/vr-frames:60\" are "
           "\"--vr-frames=60\"; a colon word that "
           "is no\n"
           "flag (\"12:30\") stays unexpected.\n"
           "A single dash before a long flag is the "
           "same flag too:\n"
           "\"-vr\", \"-vr-frames=60\", and \"-help\"; "
           "\"-VR\" stays\n"
           "unknown, and \"-hV\" still combines the "
           "short flags.\n"
           "An underscore in a long flag is a hyphen "
           "too:\n"
           "\"--vr_frames=60\" is \"--vr-frames=60\" "
           "(likewise\n"
           "\"-vr_frames\" and \"/vr_frames\"); "
           "\"--VR_FRAMES\" stays\n"
           "unknown, and \"--bogus_name\" stays "
           "unknown.\n"
           "A count may group thousands with commas or "
           "underscores:\n"
           "\"--vr-frames=54,000\" and "
           "\"--vr-frames=54_000\" are the cap;\n"
           "a misgrouped count (\"54,00\") is named "
           "not-a-count.\n"
           "A count may carry one leading plus sign: "
           "\"--vr-frames=+60\"\n"
           "is 60 frames; \"+\" alone and \"++60\" are "
           "named not-a-count.\n"
           "Spaces or tabs padding a count are ignored: "
           "\"--vr-frames= 60 \"\n"
           "is 60 frames; whitespace inside a count "
           "(\"6 0\") is named\n"
           "not-a-count.\n"
           "A count may carry its own unit: "
           "\"--vr-frames=60f\",\n"
           "\"--vr-seconds=60s\", and \"--vr-minutes=1m\" "
           "(long forms\n"
           "too); a mismatched unit "
           "(\"--vr-frames=60s\") is named\n"
           "not-a-count, never converted.\n"
           "A count may carry a decimal fraction: "
           "\"--vr-minutes=0.5\"\n"
           "and \"--vr-seconds=1.5\" are honoured when "
           "they land on a\n"
           "whole frame; a fraction of a frame "
           "(\"--vr-frames=60.5\")\n"
           "is named not-a-count, never rounded.\n"
           "A count may carry a decimal exponent: "
           "\"--vr-frames=5.4e4\"\n"
           "is the cap and \"--vr-minutes=15e-1\" is "
           "1.5 minutes;\n"
           "\"1e\" and a sub-thousandth exponent are "
           "named not-a-count.\n"
           "A count may be hexadecimal: "
           "\"--vr-frames=0xD2F0\"\n"
           "is the cap and \"--vr-seconds=0x3c\" is 60 "
           "seconds;\n"
           "\"0x\" alone and a non-hex letter are named "
           "not-a-count.\n"
           "A count may be binary: "
           "\"--vr-frames=0b1101001011110000\"\n"
           "is the cap and \"--vr-seconds=0b111100\" is "
           "60 seconds;\n"
           "\"0b\" alone and a digit past 1 are named "
           "not-a-count.\n"
           "A count may be octal: "
           "\"--vr-frames=0o151360\"\n"
           "is the cap and \"--vr-seconds=0o74\" is 60 "
           "seconds;\n"
           "\"0o\" alone and a digit past 7 are named "
           "not-a-count.\n"
           "A count may name decimal explicitly: "
           "\"--vr-frames=0d54000\"\n"
           "is the cap and \"--vr-seconds=0d60\" is 60 "
           "seconds;\n"
           "\"0d\" alone and a letter after it are named "
           "not-a-count.\n"
           "A count may be a ratio: "
           "\"--vr-minutes=1/2\"\n"
           "is half a minute and \"--vr-seconds=3/2\" is "
           "1.5 seconds;\n"
           "a ratio not exact to a thousandth "
           "(\"1/3\") and a zero\n"
           "denominator are named not-a-count, never "
           "rounded.\n"
           "A count may be a percentage of its cap: "
           "\"--vr-frames=50%\"\n"
           "is half the cap and \"--vr-seconds=10%\" is "
           "60 seconds;\n"
           "past \"100%\" is the named over-cap error "
           "and a percentage\n"
           "not exact to a thousandth is named "
           "not-a-count.\n"
           "A duration count may be clock form: "
           "\"--vr-seconds=1:30\"\n"
           "is 90 seconds and \"--vr-minutes=1:30\" is "
           "1.5 minutes;\n"
           "a colon count on \"--vr-frames\" and "
           "seconds past 59 are\n"
           "named not-a-count.\n"
           "A duration count may be ISO 8601: "
           "\"--vr-seconds=PT1M30S\"\n"
           "is 90 seconds and \"--vr-minutes=PT1M30S\" "
           "is 1.5 minutes;\n"
           "years/months (\"P1Y\") and an ISO duration "
           "on \"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A duration count may be compound units: "
           "\"--vr-seconds=1m30s\"\n"
           "is 90 seconds and \"--vr-minutes=1m30s\" "
           "is 1.5 minutes;\n"
           "a compound duration on \"--vr-frames\" "
           "and a repeated or\n"
           "out-of-order component are named "
           "not-a-count.\n"
           "A compound duration may end in "
           "milliseconds: "
           "\"--vr-seconds=500ms\"\n"
           "is half a second and "
           "\"--vr-minutes=30000ms\" is half a "
           "minute;\n"
           "a fraction of a millisecond and "
           "milliseconds on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A compound duration may end in "
           "microseconds: "
           "\"--vr-seconds=500000us\"\n"
           "is half a second and "
           "\"--vr-minutes=30000000us\" is half a "
           "minute;\n"
           "a microsecond count not a whole "
           "millisecond and "
           "microseconds on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A compound duration may end in "
           "nanoseconds: "
           "\"--vr-seconds=500000000ns\"\n"
           "is half a second and "
           "\"--vr-minutes=30000000000ns\" is half a "
           "minute;\n"
           "a nanosecond count not a whole "
           "millisecond and "
           "nanoseconds on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A compound duration may end in "
           "picoseconds: "
           "\"--vr-seconds=500000000000ps\"\n"
           "is half a second and "
           "\"--vr-minutes=30000000000000ps\" is half "
           "a minute;\n"
           "a picosecond count not a whole "
           "millisecond and "
           "picoseconds on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A compound duration may end in "
           "femtoseconds: "
           "\"--vr-seconds=500000000000000fs\"\n"
           "is half a second and "
           "\"--vr-minutes=30000000000000000fs\" is "
           "half a minute;\n"
           "a femtosecond count not a whole "
           "millisecond and "
           "femtoseconds on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A compound duration may end in "
           "attoseconds: "
           "\"--vr-seconds=500000000000000000as\"\n"
           "is half a second and "
           "\"--vr-minutes=30000000000000000000as\" "
           "is half a minute;\n"
           "an attosecond count not a whole "
           "millisecond and "
           "attoseconds on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A compound duration may end in "
           "zeptoseconds: "
           "\"--vr-seconds=500000000000000000000zs\"\n"
           "is half a second and "
           "\"--vr-minutes=30000000000000000000000zs\" "
           "is half a minute;\n"
           "a zeptosecond count not a whole "
           "millisecond and "
           "zeptoseconds on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A compound duration may end in "
           "yoctoseconds: "
           "\"--vr-seconds=500000000000000000000000ys\"\n"
           "is half a second and "
           "\"--vr-minutes=30000000000000000000000000ys\" "
           "is half a minute;\n"
           "a yoctosecond count not a whole "
           "millisecond and "
           "yoctoseconds on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A compound duration may end in "
           "rontoseconds: "
           "\"--vr-seconds=500000000000000000000000000rs\"\n"
           "is half a second and "
           "\"--vr-minutes=30000000000000000000000000000rs\" "
           "is half a minute;\n"
           "a rontosecond count not a whole "
           "millisecond and "
           "rontoseconds on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A compound duration may end in "
           "quectoseconds: "
           "\"--vr-seconds=500000000000000000000000000000qs\"\n"
           "is half a second and "
           "\"--vr-minutes=30000000000000000000000000000000qs\" "
           "is half a minute;\n"
           "a quectosecond count not a whole "
           "millisecond and "
           "quectoseconds on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A compound duration may carry "
           "deciseconds: "
           "\"--vr-seconds=5ds\"\n"
           "is half a second and "
           "\"--vr-minutes=300ds\" "
           "is half a minute;\n"
           "a decisecond fraction not a whole "
           "millisecond and "
           "deciseconds on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A compound duration may carry "
           "centiseconds: "
           "\"--vr-seconds=50cs\"\n"
           "is half a second and "
           "\"--vr-minutes=3000cs\" "
           "is half a minute;\n"
           "a centisecond fraction not a whole "
           "millisecond and "
           "centiseconds on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A compound duration may carry days: "
           "\"--vr-seconds=0.001d\"\n"
           "is 86.4 seconds and "
           "\"--vr-minutes=0.005d\" is 7.2 minutes;\n"
           "a day fraction before a finer component "
           "and days on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A compound duration may carry weeks: "
           "\"--vr-seconds=0w1m30s\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=0w0d1m30s\" is 1.5 minutes;\n"
           "a week fraction is past the cap and weeks on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A compound duration may carry fortnights: "
           "\"--vr-seconds=0fn1m30s\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=0fn0w0d1m30s\" is 1.5 minutes;\n"
           "a fortnight fraction is past the cap and "
           "fortnights on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "An ISO 8601 duration may carry a date "
           "part: \"--vr-seconds=P0DT1M30S\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=P0W0DT1M30S\" is 1.5 minutes;\n"
           "years/months and a date part on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A clock duration may carry hours: "
           "\"--vr-seconds=0:01:30\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=0:01:30\" is 1.5 minutes;\n"
           "minutes past 59 and an hours clock on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A clock duration may carry days: "
           "\"--vr-seconds=0:00:01:30\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=0:00:01:30\" is 1.5 minutes;\n"
           "hours past 23 and a days clock on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A clock duration may carry weeks: "
           "\"--vr-seconds=0:00:00:01:30\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=0:00:00:01:30\" is 1.5 minutes;\n"
           "days past 6 and a weeks clock on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A clock duration may carry fortnights: "
           "\"--vr-seconds=0:00:00:00:01:30\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=0:00:00:00:01:30\" is 1.5 "
           "minutes;\n"
           "weeks past 1 and a fortnights clock on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A compound duration may separate "
           "components with spaces: "
           "\"--vr-seconds=1m 30s\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m 30s\" is 1.5 minutes;\n"
           "a space inside a component and a spaced "
           "compound on \"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Spaces may sit between a compound "
           "number and its unit: "
           "\"--vr-seconds=1 minute 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1 m 30 s\" is 1.5 minutes;\n"
           "a space inside the digits and a fully "
           "spaced compound on \"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be joined by "
           "\"and\": "
           "\"--vr-seconds=1 minute and 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m and 30s\" is 1.5 minutes;\n"
           "a leading/trailing/doubled \"and\" and a "
           "conjoined compound on \"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a comma, optionally followed by "
           "\"and\": "
           "\"--vr-seconds=1 minute, 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m, and 30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled comma and a "
           "comma compound on \"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a plus sign: "
           "\"--vr-seconds=1 minute + 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m+30s\" is 1.5 "
           "minutes;\n"
           "a trailing/doubled plus and a "
           "plus compound on \"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a semicolon: "
           "\"--vr-seconds=1 minute; 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m;30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled semicolon "
           "and a semicolon compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by an ampersand: "
           "\"--vr-seconds=1 minute & 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m&30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled ampersand "
           "and an ampersand compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a pipe: "
           "\"--vr-seconds=1 minute | 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m|30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled pipe "
           "and a pipe compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a hyphen: "
           "\"--vr-seconds=1 minute - 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m-30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled hyphen "
           "and a hyphen compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a slash: "
           "\"--vr-seconds=1 minute / 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m/30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled slash "
           "and a slash compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a backslash: "
           "\"--vr-seconds=1 minute \\ 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m\\30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled backslash "
           "and a backslash compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a colon: "
           "\"--vr-seconds=1 minute : 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m:30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled colon "
           "and a colon compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by an underscore: "
           "\"--vr-seconds=1 minute _ 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m_30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled underscore "
           "and an underscore compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a tilde: "
           "\"--vr-seconds=1 minute ~ 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m~30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled tilde "
           "and a tilde compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a caret: "
           "\"--vr-seconds=1 minute ^ 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m^30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled caret "
           "and a caret compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by an asterisk: "
           "\"--vr-seconds=1 minute * 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m*30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled asterisk "
           "and an asterisk compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a percent sign: "
           "\"--vr-seconds=1 minute % 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m%30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled percent "
           "sign and a percent compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a hash sign: "
           "\"--vr-seconds=1 minute # 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m#30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled hash "
           "sign and a hash compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by an at sign: "
           "\"--vr-seconds=1 minute @ 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m@30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled at "
           "sign and an at-sign compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by an exclamation mark: "
           "\"--vr-seconds=1 minute ! 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m!30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled "
           "exclamation mark and an exclamation "
           "compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a question mark: "
           "\"--vr-seconds=1 minute ? 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m?30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled "
           "question mark and a question "
           "compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a dollar sign: "
           "\"--vr-seconds=1 minute $ 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m$30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled "
           "dollar sign and a dollar-sign "
           "compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by an equals sign: "
           "\"--vr-seconds=1 minute = 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m=30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled "
           "equals sign and an equals-sign "
           "compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a less-than sign: "
           "\"--vr-seconds=1 minute < 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m<30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled "
           "less-than sign and a less-than-sign "
           "compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a greater-than sign: "
           "\"--vr-seconds=1 minute > 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m>30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled "
           "greater-than sign and a "
           "greater-than-sign compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a backtick: "
           "\"--vr-seconds=1 minute ` 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m`30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled "
           "backtick and a backtick "
           "compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a single quote: "
           "\"--vr-seconds=1 minute ' 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m'30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled "
           "single quote and a single-quote "
           "compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a double quote: "
           "\"--vr-seconds=1 minute \" 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m\"30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled "
           "double quote and a double-quote "
           "compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by an open parenthesis: "
           "\"--vr-seconds=1 minute ( 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m(30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled "
           "open parenthesis and an open-paren "
           "compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a close parenthesis: "
           "\"--vr-seconds=1 minute ) 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m)30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled "
           "close parenthesis and a close-paren "
           "compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by an open bracket: "
           "\"--vr-seconds=1 minute [ 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m[30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled "
           "open bracket and an open-bracket "
           "compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a close bracket: "
           "\"--vr-seconds=1 minute ] 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m]30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled "
           "close bracket and a close-bracket "
           "compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by an open brace: "
           "\"--vr-seconds=1 minute { 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m{30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled "
           "open brace and an open-brace "
           "compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a close brace: "
           "\"--vr-seconds=1 minute } 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m}30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled "
           "close brace and a close-brace "
           "compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "Compound components may be separated "
           "by a period: "
           "\"--vr-seconds=1 minute . 30 seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=1m.30s\" is 1.5 "
           "minutes;\n"
           "a leading/trailing/doubled "
           "period and a period "
           "compound on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A duration component may use the "
           "article \"a\" or \"an\" as one: "
           "\"--vr-seconds=a minute and 30 "
           "seconds\"\n"
           "is 90 seconds and "
           "\"--vr-minutes=a minute\" is 1 "
           "minute;\n"
           "an article with no unit and an "
           "article form on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n"
           "A duration component may spell its "
           "number one to nine hundred "
           "ninety-nine duoquadragintillion nine "
           "hundred ninety-nine "
           "unquadragintillion nine hundred "
           "ninety-nine quadragintillion nine "
           "hundred ninety-nine novemtrigintillion nine "
           "hundred ninety-nine octotrigintillion nine "
           "hundred ninety-nine septentrigintillion nine "
           "hundred ninety-nine sextrigintillion nine "
           "hundred ninety-nine quinquetrigintillion nine "
           "hundred ninety-nine quattuortrigintillion nine "
           "hundred ninety-nine tretrigintillion nine "
           "hundred ninety-nine duotrigintillion nine "
           "hundred ninety-nine untrigintillion nine "
           "hundred ninety-nine trigintillion "
           "nine hundred ninety-nine novemvigintillion "
           "nine hundred ninety-nine octovigintillion "
           "nine hundred ninety-nine septenvigintillion "
           "nine hundred ninety-nine sexvigintillion "
           "nine hundred ninety-nine quinquavigintillion "
           "nine hundred ninety-nine quattuorvigintillion "
           "nine hundred ninety-nine trevigintillion "
           "nine hundred ninety-nine duovigintillion "
           "nine hundred ninety-nine unvigintillion "
           "nine hundred ninety-nine vigintillion "
           "nine hundred "
           "ninety-nine novemdecillion nine "
           "hundred ninety-nine octodecillion "
           "nine "
           "hundred ninety-nine septendecillion "
           "nine "
           "hundred ninety-nine sexdecillion "
           "nine "
           "hundred ninety-nine "
           "quindecillion nine hundred "
           "ninety-nine quattuordecillion "
           "nine hundred ninety-nine "
           "tredecillion nine hundred "
           "ninety-nine duodecillion "
           "nine hundred ninety-nine "
           "undecillion "
           "nine hundred ninety-nine "
           "decillion "
           "nine hundred ninety-nine "
           "nonillion nine hundred "
           "ninety-nine octillion nine "
           "hundred ninety-nine septillion "
           "nine hundred ninety-nine "
           "sextillion nine hundred "
           "ninety-nine quintillion nine "
           "hundred ninety-nine quadrillion "
           "nine hundred ninety-nine trillion "
           "nine hundred "
           "ninety-nine billion nine hundred "
           "ninety-nine million nine hundred "
           "ninety-nine thousand nine hundred "
           "ninety-nine:\n"
           "\"--vr-seconds=one minute and "
           "thirty-one seconds\"\n"
           "is 91 seconds, "
           "\"--vr-seconds=ninety nonillion "
           "quectoseconds\" is 90 seconds and "
           "\"--vr-minutes=two minutes\" is 2 "
           "minutes;\n"
           "a word with no unit, bare "
           "duoquadragintillion, "
           "and a word form on "
           "\"--vr-frames\"\n"
           "are named not-a-count.\n";
}

std::string vr_run_version_text() {
    return std::string("linkpoint-oculus ") +
           kLinkpointOculusVersion + "\n";
}

std::vector<std::string> validate_frame_end_layers(
    const std::vector<const void*>& layers) {
    std::vector<std::string> problems;
    for (size_t i = 0; i < layers.size(); ++i)
        if (layers[i] == nullptr)
            problems.push_back("frame-end layer " +
                               std::to_string(i) +
                               " pointer is null");
    return problems;
}

std::string xr_frame_summary(const XrFrameProbe& probe) {
    if (probe.frames_target > 1 && probe.frames_ended > 0) {
        std::string out =
            "OpenXR frame loop completed (probe): " +
            std::to_string(probe.frames_ended) + " of " +
            std::to_string(probe.frames_target) +
            " frames ended (" +
            std::to_string(probe.frames_should_render) +
            " shouldRender, last period " +
            std::to_string(probe.predicted_display_period) +
            " ns), images acquired/waited/released " +
            std::to_string(probe.images_acquired) + "/" +
            std::to_string(probe.images_waited) + "/" +
            std::to_string(probe.images_released) + ", " +
            std::to_string(probe.layers_submitted) +
            (probe.layers_submitted == 1 ? " layer" : " layers") +
            " submitted, session " +
            (probe.session_ended ? "ended" : "not ended");
        if (!probe.loop_stop_reason.empty())
            out += "; stopped early: " + probe.loop_stop_reason;
        if (!probe.reason.empty()) out += "; " + probe.reason;
        return out;
    }
    if (probe.frame_ended) {
        std::string out =
            "OpenXR frame cycle completed (probe): session "
            "begun, frame waited (shouldRender " +
            std::string(probe.should_render ? "true" : "false") +
            ", period " +
            std::to_string(probe.predicted_display_period) +
            " ns), images acquired/waited/released " +
            std::to_string(probe.images_acquired) + "/" +
            std::to_string(probe.images_waited) + "/" +
            std::to_string(probe.images_released) +
            ", frame ended (" +
            std::to_string(probe.layers_submitted) +
            (probe.layers_submitted == 1 ? " layer" : " layers") +
            " submitted), session " +
            (probe.session_ended ? "ended" : "not ended");
        if (!probe.reason.empty()) out += "; " + probe.reason;
        return out;
    }
    if (probe.attempted) {
        std::string out = "OpenXR frame cycle failed: " +
                          (probe.reason.empty()
                               ? std::string("frame not ended")
                               : probe.reason);
        if (probe.xr_result_reported)
            out += " (result " +
                   std::to_string(probe.xr_result) + ")";
        return out;
    }
    if (!probe.blockers.empty()) {
        std::string out =
            "OpenXR frame cycle not attempted: " +
            probe.blockers[0];
        if (probe.blockers.size() > 1)
            out += " (+" +
                   std::to_string(probe.blockers.size() - 1) +
                   " more)";
        return out;
    }
    if (!probe.reason.empty())
        return "OpenXR frame cycle not attempted: " +
               probe.reason;
    return "OpenXR frame cycle not attempted: " +
           xr_swapchain_summary(probe.swapchain_probe);
}

#if defined(LINKPOINT_OCULUS_HAVE_OPENXR)

namespace {

// Drains pending events, recording the latest state for our
// session. Returns false (with the XrResult) on a poll error
// other than XR_EVENT_UNAVAILABLE.
bool drain_events(XrInstance instance, XrSession session,
                  XrFrameProbe* out) {
    for (;;) {
        // XrEventDataBuffer: type + next + 4000 varying bytes.
        alignas(8) uint8_t buffer[4016] = {};
        *reinterpret_cast<int32_t*>(buffer) =
            kXrTypeEventDataBuffer;
        const XrResult rc = xrPollEvent(
            instance,
            reinterpret_cast<XrEventDataBuffer*>(buffer));
        if (rc == XR_EVENT_UNAVAILABLE) return true;
        if (XR_FAILED(rc)) {
            out->xr_result_reported = true;
            out->xr_result = static_cast<int32_t>(rc);
            return false;
        }
        const auto* header =
            reinterpret_cast<const EventDataSessionStateChangedMirror*>(
                buffer);
        if (header->type ==
                kXrTypeEventDataSessionStateChanged &&
            header->session == session)
            out->last_session_state = header->state;
    }
}

// Bounded wait until the state action leaves kWaitForReady.
// Returns that action; on poll error or bound exhaustion the
// reason is named and kGiveUp returned.
FrameProbeAction wait_for_action(XrInstance instance,
                                 XrSession session, bool begun,
                                 XrFrameProbe* out,
                                 const char* phase,
                                 uint32_t max_polls =
                                     kFrameProbeMaxEventPolls) {
    for (uint32_t poll = 0; poll < max_polls; ++poll) {
        if (!drain_events(instance, session, out)) {
            out->reason = std::string("xrPollEvent failed while ") +
                          phase;
            return FrameProbeAction::kGiveUp;
        }
        const FrameProbeAction action =
            frame_probe_action_for_state(out->last_session_state,
                                         begun);
        if (action != FrameProbeAction::kWaitForReady)
            return action;
        std::this_thread::sleep_for(std::chrono::milliseconds(
            kFrameProbeEventPollSleepMs));
    }
    out->reason =
        std::string("session state still ") +
        xr_session_state_name(out->last_session_state) +
        " after the bounded event poll while " + phase;
    return FrameProbeAction::kGiveUp;
}

bool fail(XrFrameProbe* out, XrResult rc, const char* what) {
    out->xr_result_reported = true;
    out->xr_result = static_cast<int32_t>(rc);
    out->reason = what;
    return false;
}

}  // namespace

XrFrameProbe probe_xr_frame_cycle(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path,
    const XrFrameObserver& frame_observer,
    const XrAcquiredImagesObserver& acquired_observer,
    const XrFrameEndLayerProvider& frame_end_provider,
    uint32_t max_frames,
    const XrFrameSessionHooks& session_hooks) {
    XrFrameProbe out;
    out.frames_target = max_frames;
    const std::vector<std::string> target_problems =
        validate_frame_loop_target(max_frames);
    if (!target_problems.empty()) {
        out.blockers = target_problems;
        return out;
    }
    XrSwapchainObserver observer =
        [&](const XrSwapchainLiveHandles& live) {
        const XrInstance instance =
            static_cast<XrInstance>(live.instance);
        const XrSession session =
            static_cast<XrSession>(live.session);
        const ProbeResult empty_probe;
        const XrFrameInputs inputs = build_xr_frame_inputs(
            live.probe ? *live.probe : empty_probe,
            session != XR_NULL_HANDLE,
            static_cast<uint32_t>(live.swapchains.size()),
            live.images_per_eye);
        if (!inputs.ready()) {
            out.blockers = inputs.blockers;
            return;
        }

        // M19.25 session hooks: setup now that every live
        // handle exists; the guard runs teardown on every
        // return below, before the swapchains/session/
        // device this observer is nested inside die.
        if (session_hooks.setup) session_hooks.setup(live);
        struct SessionHooksGuard {
            const XrFrameSessionHooks& hooks;
            ~SessionHooksGuard() {
                if (hooks.teardown) hooks.teardown();
            }
        } session_hooks_guard{session_hooks};

        // READY gate, bounded: no wearer, no hang. A
        // sustained target (M19.28) waits up to 30 s so the
        // wearer can don the headset; a probe keeps 500 ms.
        const FrameProbeAction ready_action = wait_for_action(
            instance, session, false, &out,
            "waiting for READY",
            frame_ready_max_event_polls(max_frames));
        if (ready_action != FrameProbeAction::kBeginSession) {
            if (out.reason.empty())
                out.reason =
                    "session reached " +
                    xr_session_state_name(out.last_session_state) +
                    " before READY — frame cycle not attempted";
            return;
        }

        SessionBeginInfoMirror begin_info;
        begin_info.primary_view_configuration_type =
            inputs.view_configuration_type;
        out.attempted = true;
        XrResult rc = xrBeginSession(
            session,
            reinterpret_cast<const XrSessionBeginInfo*>(
                &begin_info));
        if (XR_FAILED(rc)) {
            fail(&out, rc, "xrBeginSession failed");
            return;
        }
        out.session_begun = true;

        // Bounded frame loop (M19.19; max_frames 1 is the
        // original single cycle). After xrBeginFrame,
        // xrEndFrame runs on every path — an un-ended frame
        // wedges the runtime. Between frames, events are
        // drained and the loop stops, named, if the session
        // leaves the running states; any frame failure also
        // stops the loop rather than repeating a broken cycle.
        for (uint32_t frame_index = 0;
             frame_index < max_frames; ++frame_index) {
        if (frame_index > 0) {
            if (!drain_events(instance, session, &out)) {
                out.loop_stop_reason =
                    "xrPollEvent failed between frames";
                if (out.reason.empty())
                    out.reason = out.loop_stop_reason;
                break;
            }
            if (frame_probe_action_for_state(
                    out.last_session_state, true) !=
                FrameProbeAction::kRunFrame) {
                out.loop_stop_reason =
                    "session state " +
                    xr_session_state_name(
                        out.last_session_state) +
                    " after " +
                    std::to_string(out.frames_ended) +
                    " frames";
                break;
            }
        }
        // Per-frame truth resets; aggregates accumulate.
        out.frame_waited = false;
        out.should_render_reported = false;
        out.should_render = false;
        out.frame_begun = false;
        out.frame_ended = false;
        out.acquired_image_indices.clear();
        uint32_t frame_images_released = 0;
        uint32_t frame_images_waited = 0;
        const FrameWaitInfoMirror wait_info;
        FrameStateMirror frame_state;
        rc = xrWaitFrame(
            session,
            reinterpret_cast<const XrFrameWaitInfo*>(&wait_info),
            reinterpret_cast<XrFrameState*>(&frame_state));
        if (XR_SUCCEEDED(rc)) {
            out.frame_waited = true;
            ++out.frames_waited;
            out.should_render_reported = true;
            out.should_render = frame_state.should_render != 0;
            if (out.should_render) ++out.frames_should_render;
            out.predicted_display_time =
                frame_state.predicted_display_time;
            out.predicted_display_period =
                frame_state.predicted_display_period;
            const FrameBeginInfoMirror frame_begin;
            rc = xrBeginFrame(
                session,
                reinterpret_cast<const XrFrameBeginInfo*>(
                    &frame_begin));
            if (XR_SUCCEEDED(rc)) {
                out.frame_begun = true;
                ++out.frames_begun;
                XrFrameLiveHandles live_frame;
                live_frame.instance = instance;
                live_frame.session = session;
                live_frame.predicted_display_time =
                    out.predicted_display_time;
                live_frame.view_configuration_type =
                    inputs.view_configuration_type;
                live_frame.should_render = out.should_render;
                live_frame.swapchains = live.swapchains;
                live_frame.eyes = live.eyes;
                live_frame.images_per_eye =
                    live.images_per_eye;
                live_frame.vk_device = live.vk_device;
                live_frame.vk_queue = live.vk_queue;
                live_frame.vk_instance = live.vk_instance;
                live_frame.vk_physical_device =
                    live.vk_physical_device;
                live_frame.graphics_queue_count =
                    live.graphics_queue_count;
                live_frame.graphics_queue_family =
                    live.graphics_queue_family;
                live_frame.usage_flags = live.usage_flags;
                live_frame.format = live.format;
                live_frame.images = live.images;
                if (frame_observer) frame_observer(live_frame);
                if (out.should_render) {
                    std::vector<XrSwapchain> acquired;
                    for (void* handle : live.swapchains) {
                        const XrSwapchain swapchain =
                            static_cast<XrSwapchain>(handle);
                        const SwapchainImageAcquireInfoMirror
                            acquire_info;
                        uint32_t index = 0;
                        rc = xrAcquireSwapchainImage(
                            swapchain,
                            reinterpret_cast<
                                const XrSwapchainImageAcquireInfo*>(
                                &acquire_info),
                            &index);
                        if (XR_FAILED(rc)) {
                            fail(&out, rc,
                                 "xrAcquireSwapchainImage failed");
                            break;
                        }
                        acquired.push_back(swapchain);
                        ++out.images_acquired;
                        out.acquired_image_indices.push_back(index);
                        const SwapchainImageWaitInfoMirror
                            image_wait;
                        rc = xrWaitSwapchainImage(
                            swapchain,
                            reinterpret_cast<
                                const XrSwapchainImageWaitInfo*>(
                                &image_wait));
                        if (rc == XR_TIMEOUT_EXPIRED) {
                            fail(&out, rc,
                                 "xrWaitSwapchainImage timed out");
                            break;
                        }
                        if (XR_FAILED(rc)) {
                            fail(&out, rc,
                                 "xrWaitSwapchainImage failed");
                            break;
                        }
                        ++out.images_waited;
                        ++frame_images_waited;
                    }
                    // M19.17: both eyes acquired and waited —
                    // the only valid write window. A partial
                    // acquire/wait never reaches the observer;
                    // release below still runs for whatever
                    // was acquired.
                    if (acquired_observer &&
                        acquired.size() ==
                            live.swapchains.size() &&
                        frame_images_waited ==
                            live.swapchains.size())
                        acquired_observer(
                            live_frame,
                            out.acquired_image_indices);
                    // Release everything acquired, reverse
                    // order, whatever happened above.
                    for (auto it = acquired.rbegin();
                         it != acquired.rend(); ++it) {
                        const SwapchainImageReleaseInfoMirror
                            release_info;
                        const XrResult release_rc =
                            xrReleaseSwapchainImage(
                                *it,
                                reinterpret_cast<
                                    const XrSwapchainImageReleaseInfo*>(
                                    &release_info));
                        if (XR_SUCCEEDED(release_rc)) {
                            ++out.images_released;
                            ++frame_images_released;
                        } else if (out.reason.empty()) {
                            fail(&out, release_rc,
                                 "xrReleaseSwapchainImage failed");
                        }
                    }
                }
                // M19.18: layers for xrEndFrame, asked for
                // only now — after release, when a provider
                // can honestly know whether the images were
                // written and handed back. A blocked layer
                // list still ends the frame, with zero
                // layers and the blocker named.
                XrFrameEndSubmission submission;
                if (frame_end_provider)
                    submission = frame_end_provider(
                        live_frame, out.acquired_image_indices,
                        frame_images_released);
                const std::vector<std::string> layer_problems =
                    validate_frame_end_layers(submission.layers);
                FrameEndInfoMirror frame_end;
                frame_end.display_time =
                    out.predicted_display_time;
                frame_end.environment_blend_mode =
                    inputs.blend_mode;
                if (layer_problems.empty() &&
                    !submission.layers.empty()) {
                    frame_end.layer_count = static_cast<uint32_t>(
                        submission.layers.size());
                    frame_end.layers = submission.layers.data();
                } else if (!layer_problems.empty() &&
                           out.reason.empty()) {
                    out.reason = layer_problems[0] +
                                 " — frame ended with zero "
                                 "layers";
                }
                rc = xrEndFrame(
                    session,
                    reinterpret_cast<const XrFrameEndInfo*>(
                        &frame_end));
                if (XR_SUCCEEDED(rc)) {
                    out.frame_ended = true;
                    ++out.frames_ended;
                    out.layers_submitted +=
                        frame_end.layer_count;
                } else if (out.reason.empty()) {
                    fail(&out, rc, "xrEndFrame failed");
                }
                // Whatever the layers named (reference space)
                // dies only after xrEndFrame was attempted.
                if (submission.cleanup) submission.cleanup();
            } else {
                fail(&out, rc, "xrBeginFrame failed");
            }
        } else {
            fail(&out, rc, "xrWaitFrame failed");
        }
        if (!out.frame_ended || !out.reason.empty()) {
            if (frame_index + 1 < max_frames)
                out.loop_stop_reason =
                    out.reason.empty()
                        ? "frame did not end"
                        : out.reason;
            break;
        }
        }  // bounded frame loop

        // Orderly exit, bounded: STOPPING makes xrEndSession
        // legal; without it the session is destroyed begun and
        // that is named, never waited on forever.
        rc = xrRequestExitSession(session);
        if (XR_FAILED(rc)) {
            if (out.reason.empty())
                fail(&out, rc, "xrRequestExitSession failed");
            return;
        }
        const std::string frame_reason = out.reason;
        const FrameProbeAction stop_action = wait_for_action(
            instance, session, true, &out,
            "waiting for STOPPING");
        if (stop_action == FrameProbeAction::kEndSession) {
            out.reason = frame_reason;
            rc = xrEndSession(session);
            if (XR_SUCCEEDED(rc)) {
                out.session_ended = true;
            } else if (out.reason.empty()) {
                fail(&out, rc, "xrEndSession failed");
            }
        } else if (out.reason.empty() ||
                   out.reason == frame_reason) {
            out.reason =
                (frame_reason.empty() ? std::string()
                                      : frame_reason + "; ") +
                "STOPPING not observed — session destroyed "
                "while begun";
        }
    };
    out.swapchain_probe = probe_create_xr_swapchains(
        probe, loader, path, observer);
    if (!out.attempted && out.blockers.empty() &&
        out.reason.empty()) {
        // The swapchain leg stopped before the observer ran; its
        // blockers/reason are the honest frame line too.
        out.blockers = out.swapchain_probe.blockers;
        out.reason = out.swapchain_probe.reason;
    }
    return out;
}

#else  // no OpenXR SDK at build time

XrFrameProbe probe_xr_frame_cycle(
    const ProbeResult& probe, const VulkanLoaderProbe& loader,
    const std::string& path,
    const XrFrameObserver&,
    const XrAcquiredImagesObserver&,
    const XrFrameEndLayerProvider&, uint32_t max_frames,
    const XrFrameSessionHooks&) {
    XrFrameProbe out;
    out.frames_target = max_frames;
    const std::vector<std::string> target_problems =
        validate_frame_loop_target(max_frames);
    if (!target_problems.empty()) {
        out.blockers = target_problems;
        return out;
    }
    out.swapchain_probe =
        probe_create_xr_swapchains(probe, loader, path);
    out.blockers = out.swapchain_probe.blockers;
    out.reason = out.swapchain_probe.reason;
    if (out.blockers.empty() && out.reason.empty())
        out.reason =
            "built without the OpenXR SDK — no frame attempted";
    return out;
}

#endif

}  // namespace lpoculus
