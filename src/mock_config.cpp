#include "smartelevator/mock_hardware.hpp"
#include "json.hpp"
#include <cmath>
#include <fstream>
#include <limits>
#include <set>
#include <stdexcept>

namespace smartelevator::physical::mock {
namespace {
using Json = nlohmann::json;
constexpr std::size_t byte_limit = 65536;
void require(bool ok, const char* why) {
    if (!ok) throw std::invalid_argument(why);
}
void shape(const Json& o, std::initializer_list<const char*> names) {
    require(o.is_object() && o.size() == names.size(), "Invalid mock object or field count");
    for (auto name : names) require(o.contains(name), "Missing mock field");
}
double number(const Json& v, bool positive = true) {
    require(v.is_number(), "Expected numeric mock quantity");
    const double n = v.get<double>();
    require(std::isfinite(n) && (!positive || n > 0), "Invalid mock quantity");
    return n;
}
Id positiveId(const Json& v) {
    require(v.is_number_unsigned() && v.get<Id>() > 0, "Expected positive integer");
    return v.get<Id>();
}
std::int64_t floorId(const Json& v) {
    require(v.is_number_integer() && (!v.is_number_unsigned() ||
            v.get<Id>() <= static_cast<Id>(std::numeric_limits<std::int64_t>::max())), "Invalid floor ID");
    return v.get<std::int64_t>();
}
void exactSet(const Json& list, std::set<std::string> required) {
    require(list.is_array(), "Expected capability list");
    for (const auto& v : list)
        require(v.is_string() && required.erase(v.get<std::string>()) == 1, "Unknown or duplicate capability");
    require(required.empty(), "Missing mock capability");
}
std::string label(const Json& v) {
    require(v.is_string(), "Missing mock label");
    auto s = v.get<std::string>();
    require(!s.empty() && s.size() <= 64 &&
            s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") ==
            std::string::npos, "Invalid mock label");
    return s;
}
} // namespace

Config parseMock(const std::string& text) {
    require(text.size() <= byte_limit && text.find('\0') == std::string::npos, "Invalid mock input size or NUL");
    std::vector<std::set<std::string>> keys;
    using Parse = Json::parse_event_t;
    Json root;
    try {
        root = Json::parse(text, [&](int depth, Parse event, Json& v) {
            require(depth <= 8, "Excessive mock nesting");
            if (event == Parse::object_start) keys.emplace_back();
            if (event == Parse::key)
                require(keys.back().insert(v.get<std::string>()).second, "Duplicate mock key");
            if (event == Parse::object_end) keys.pop_back();
            return true;
        });
    } catch (const Json::exception&) {
        throw std::invalid_argument("Invalid mock JSON");
    }
    shape(root, {"meta","geometry","drive","sensors","safety","execution"});
    const auto &m = root.at("meta"), &g = root.at("geometry"), &d = root.at("drive"),
               &s = root.at("sensors"), &a = root.at("safety"), &e = root.at("execution");
    shape(m, {"version","profile","revision","mode","origin","elevator","calibration","evidenceRef","capabilities"});
    require(m["version"] == "1.0" && m["mode"] == "mock" && m["origin"] == "synthetic" &&
            m["calibration"] == "synthetic" && m["evidenceRef"].is_null(), "Only synthetic mock 1.0 is supported");
    Config c{};
    c.name = label(m["profile"]);
    c.elevator = label(m["elevator"]);
    auto& p = c.car;
    p.revision = positiveId(m["revision"]);
    shape(d, {"adapter","motorProfile","driverProfile","mechanism","upSign","speedMmS","accelMmS2",
              "encoder","countsPerMm"});
    require(d["adapter"] == "mock-drive" && d["motorProfile"] == "synthetic-motor" &&
            d["driverProfile"] == "synthetic-driver" && d["mechanism"] == "mock-lift" &&
            floorId(d["upSign"]) == 1, "Unsupported mock drive");
    c.speed = number(d["speedMmS"]);
    c.acceleration = number(d["accelMmS2"]);
    p.encoder_required = !d["encoder"].is_null();
    if (p.encoder_required) {
        require(d["encoder"] == "mock-encoder", "Unsupported encoder");
        number(d["countsPerMm"]);
    } else require(d["countsPerMm"].is_null(), "Unexpected encoder calibration");

    shape(s, {"distance","distanceCalibration","weight","weightCalibration","kgPerG","door","doorMode",
              "actuator","upper","lower","maxAgeMs"});
    require(s["distance"] == "mock-distance" && s["distanceCalibration"] == "synthetic-linear-mm" &&
            s["weight"] == "mock-weight" && s["weightCalibration"] == "synthetic-tared-g" &&
            s["door"] == "mock-contact" && s["upper"] == "mock-upper" && s["lower"] == "mock-lower",
            "Unsupported mock sensor or calibration");
    p.actuated_doors = s["doorMode"] == "actuated";
    require(p.actuated_doors ? s["actuator"] == "mock-actuator" :
            (s["doorMode"] == "manual" && s["actuator"].is_null()), "Door mode and actuator mismatch");
    std::set<std::string> required{"drive","distance","weight","door","lower","upper","stop","retention","isolation"};
    if (p.encoder_required) required.insert("encoder");
    if (p.actuated_doors) required.insert("actuation");
    exactSet(m["capabilities"], required);
    p.freshness_ms = positiveId(s["maxAgeMs"]);

    shape(e, {"protocol","endpoint","correlation","telemetryMs","ackMs","linkMs","deployment","bindings"});
    require(e["protocol"] == "exec-1" && e["endpoint"] == "mock-channel" &&
            e["correlation"] == "session-operation" && e["deployment"] == "mock" &&
            e["bindings"] == "synthetic-io", "Unsupported mock execution binding");
    p.link_ms = positiveId(e["linkMs"]);
    c.period = positiveId(e["telemetryMs"]);
    require(c.period < p.freshness_ms && c.period < p.link_ms &&
            positiveId(e["ackMs"]) < p.link_ms && c.period <= 60000, "Incompatible mock timing");

    shape(a, {"inhibits","maxLoadG","stopMs","stopMm","holdG","driftMm","holdMs","emergency","retention","isolation"});
    exactSet(a["inhibits"], {"door","position","load","limit","conflict","link","emergency","reset","power","authority"});
    require(a["emergency"] == "mock-stop" && a["retention"] == "mock-restraint" &&
            a["isolation"] == "mock-isolation", "Invalid mock protection");
    p.maximum_g = number(a["maxLoadG"]);
    c.kg_per_g = number(s["kgPerG"]);
    require(std::isfinite(p.maximum_g * c.kg_per_g) && number(a["holdG"]) >= p.maximum_g &&
            positiveId(a["stopMs"]) >= c.period && positiveId(a["holdMs"]) >= c.period, "Invalid mock load or duration");
    const double stop = number(a["stopMm"]), drift = number(a["driftMm"], false);

    shape(g, {"origin","positive","floors","start","minMm","maxMm","toleranceMm"});
    require(g["origin"] == "mock-datum" && g["positive"] == "up" && g["floors"].is_array() &&
            !g["floors"].empty(), "Unsupported mock geometry");
    p.start = floorId(g["start"]);
    p.minimum_mm = number(g["minMm"], false);
    p.maximum_mm = number(g["maxMm"], false);
    p.tolerance_mm = number(g["toleranceMm"]);
    const double dt = static_cast<double>(c.period) / 1000;
    require(std::isfinite(p.maximum_mm - p.minimum_mm) && drift >= 0 && drift <= p.tolerance_mm &&
            c.speed * dt <= p.tolerance_mm && c.speed * dt <= stop &&
            std::isfinite(c.acceleration * dt) && c.acceleration * dt * dt > 0,
            "Unsupported sampling, motion or tolerance");
    bool found = false;
    for (const auto& f : g["floors"]) {
        shape(f, {"id","mm"});
        const auto id = floorId(f["id"]);
        const double mm = number(f["mm"], false);
        require(mm - p.minimum_mm > p.tolerance_mm + stop + drift &&
                p.maximum_mm - mm > p.tolerance_mm + stop + drift, "Insufficient travel margin");
        if (!p.landings.empty()) {
            const auto& prev = p.landings.back();
            require(id > prev.floor && mm - p.tolerance_mm > prev.height_mm + p.tolerance_mm,
                    "Unordered or overlapping landings");
        }
        found |= id == p.start;
        p.landings.push_back({id, mm});
    }
    require(found, "Unknown mock start");
    return c;
}

Config loadMock(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    require(in.is_open(), "Cannot open mock profile");
    std::string text(byte_limit + 1, '\0');
    in.read(text.data(), static_cast<std::streamsize>(text.size()));
    require(!in.bad() && in.eof(), "Unreadable or oversized mock profile");
    text.resize(static_cast<std::size_t>(in.gcount()));
    return parseMock(text);
}
} // namespace smartelevator::physical::mock
