#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <stdexcept>
#include <jansson.h>
namespace bjus {
struct Entry { std::string path, sha; uint64_t size; };
struct Manifest { std::string game, version, raw, sig; int64_t seq=0; std::map<std::string,Entry> files; std::set<std::string> protectedPaths; };
constexpr const char* GAME="BEYOND JUMP ULTIMATE STARS";
#ifdef BJUS_TEST_KEY
constexpr const char* KEY=BJUS_TEST_KEY;
#else
constexpr const char* KEY="edbd3bcd2c4fcc68c8ab97fe0926da46f7dac618a17083eeeea1799826840cf6";
#endif
constexpr const char* BASE="https://pub-ff41a1b7380747feb7be236117d721a6.r2.dev/";
constexpr const char* ENGINE_URL="https://github.com/juanp9180-cmyk/ikemen-nx/releases/download/v0.3.0/ikemen.nro";
constexpr const char* ENGINE_SHA="4d0076cf2ff79efdfbaf0b46334a8571e28eb66d7114b839f49ffe163b38ee43";
constexpr uint64_t ENGINE_SIZE=39461403;
constexpr uint64_t MAX_FILE=0xffffffffULL;
constexpr size_t MAX_MANIFEST=16*1024*1024;
std::string lower(std::string s);
std::string trim(std::string s);
bool hexstr(const std::string& s,size_t n);
bool path_ok(const std::string& s);
bool scope_ok(const std::string& p);
bool protected_path(const Manifest& m,const std::string& p);
std::string digest(const std::string& bytes);
bool file_hash(const std::string& p,uint64_t bytes,const std::string& sha);
Manifest parse_signed(const std::string& bytes,const std::string& sig,const std::string& key=KEY);
struct Latest { std::string manifest,sig,sha,version; int64_t seq; uint64_t size; };
Latest parse_latest(const std::string& text);
std::string object_url(const Entry& e);
constexpr const char* APP_VERSION="0.1.4";
constexpr const char* APP_FALLBACK="https://raw.githubusercontent.com/hollowgreen/BJUS-NX-Installer/main/updates/releases.json";
constexpr const char* APP_REPO="https://api.github.com/repos/hollowgreen/BJUS-NX-Installer/releases?per_page=10";
struct AppRelease {std::string version,url,sha;uint64_t size=0;};
AppRelease parse_app_release(const std::string& releases,const std::string& current);
bool validate_launcher_nro(const std::string& path,const std::string& version);
std::string config_text();
std::string fix_config(const std::string& text);
}
