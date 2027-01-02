#pragma once
#include "hud.hpp"
#include <functional>
#include <future>
#include <vector>

// Custom build: the optional AI model. It runs on this computer under Ollama,
// which people install themselves. Nothing here talks to anything but
// 127.0.0.1, and the app works fully without it.
namespace hud::ai {
constexpr const char* model="qwen3.5:4b";
enum class State {Checking,NoOllama,Missing,Downloading,Installed,Removing};
struct Status {
    State state=State::Checking;
    double done=0,total=0; // Bytes, while downloading.
    double disk=0;         // Bytes the installed model takes.
    wstring error;
    bool failing=false; // Installed, but the last question got no answer.
};
// The last known answer. Asks Ollama again when that is getting old.
Status status();
bool installed();
void install();
void cancel();
void remove();
void recheck();
// Whether the Ollama app is on this computer, and a way to open it.
bool ollamaHere();
bool startOllama();
// One reply to one question, or an empty string. Blocks: call from a worker.
std::string ask(const std::string& system,const std::string& prompt,int words=160);
// The same, on its own thread.
std::future<std::string> askLater(std::string system,std::string prompt,int words=160);
// Frees the memory at once.
void unload();
// Readers, kept apart so they can be tested without Ollama.
double readInstalled(const std::string& tags);                       // Bytes, or -1.
bool readProgress(const std::string& line,double& done,double& total,std::string& error);
// The whole of a reply as text, line breaks kept.
std::wstring replyText(const std::string& utf8);
std::string readReply(const std::string& json);
// A whole reply as text, line breaks kept.
std::wstring replyText(const std::string& utf8);
// The OSINTwire briefing, read from a reply: up to five points and two labelled lines.
struct Brief {std::vector<std::wstring> lines;std::wstring change,watch;};
Brief readBrief(const std::wstring& reply);
// Turns the post numbers after each point into who wrote them. Once any point
// names a post, those that name none are left out as unsupported.
void cite(Brief& brief,const std::vector<std::wstring>& accounts);
// Text safe to place in a request.
std::string quoted(const std::string& text);

// Sends one request. Gives the HTTP status, or 0 when nothing answered.
long transport(const char* method,const char* path,const std::string& body,long seconds,
               const std::function<bool(const char*,size_t)>& chunk);
}
