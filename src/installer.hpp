#pragma once
#include "core.hpp"
#include <functional>
namespace bjus {
struct Progress { std::string phase, file; uint64_t done=0,total=0; size_t index=0,count=0; };
using Feedback=std::function<bool(const Progress&)>;
using Confirm=std::function<bool(const Progress&)>;
struct Paths { std::string root, game, stage, state, pending, engine; explicit Paths(std::string dir); };
bool exists_file(const std::string& p);
bool exists_any(const std::string& p);
uint64_t size_file(const std::string& p);
std::string read_file(const std::string& p,size_t max);
void make_dirs(const std::string& path);
void write_atomic(const std::string& path,const std::string& bytes);
Manifest load_local(const Paths& paths);
bool game_ready(const Paths& paths);
// Testable transaction core. The production caller supplies only verified publisher metadata.
using Fetch=std::function<void(const std::string&,const std::string&,uint64_t,const std::string&,const Feedback&,Progress,bool)>;
void sync_manifest(const Paths& paths,const Manifest& target,const Fetch& fetch,const Feedback& feedback,const Confirm& confirm,const std::function<uint64_t()>& free_bytes,bool repair);
void sync_game(const Paths& paths,const Feedback& feedback,const Confirm& confirm,const std::function<uint64_t()>& free_bytes,bool repair);
}
