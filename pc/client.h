// The viewer without its window: finds the 3DS, talks to it, decodes picture and sound.
#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "../common/proto.h"

struct Found { std::string ip; bool new3ds, busy; double seen; };

// Sound: blocks come in as they arrive, a steady 48 kHz stream goes out.
class Sound {
public:
	void reset();
	void packet(const uint8_t *p, size_t n);
	void pull(int16_t *out, int frames);             // stereo, 48 kHz
	double buffered_ms();
	std::atomic<int> underruns{0}, filled{0};
private:
	std::mutex m;
	std::vector<int16_t> q;                          // stereo samples at the 3DS's rate
	size_t head = 0;
	double pos = 0, level = 0, fade = 0;
	double last_packet = 0;
	double target = 0;                               // samples kept in hand; more after the sound broke off
	bool playing = false, started = false;
	uint32_t last_us = 0;
	double out_us = 0;                               // where the sound that we have ends, on the 3DS's clock
	int16_t tail[320] = {};
	size_t have() const { return q.size() / 2 - head; }
};

enum class Phase { Searching, Connecting, NeedCode, Streaming };

class Client {
public:
	Client();
	~Client();
	// Called from other threads when something is new: 'p' picture, 's' state.
	std::function<void(char)> notify;
	void begin();
	void choose(const std::string &ip);              // connect to this one now
	void enter_code(int code);
	void disconnect();                               // and stay disconnected until choose()
	void options(const McOptions &o);
	void known_code(int c) { code = c; }
	int  code_now() const { return code; }

	Phase phase() const { return ph; }
	bool code_was_wrong() const { return wrong; }
	std::string peer();
	std::vector<Found> found();
	McStatus status();
	double kbytes_per_s() const { return rate; }

	// Copies a screen as 32 bit BGRX. Returns false if it has not changed since `serial`.
	bool picture(int screen, uint32_t *dst, uint32_t &serial);
	Sound sound;
	std::atomic<uint32_t> pictures[2] = {};
	std::string trouble();                           // last reason for a lost connection
private:
	void search();
	void run();
	bool session(const std::string &ip);
	void video(const uint8_t *p, size_t n, int flags);
	void colour(int screen, int x0, int x1);
	bool send_message(int type, const void *p, uint32_t n);
	void say(char c) { if (notify) notify(c); }
	void set_phase(Phase p) { ph = p; say('s'); }

	std::atomic<bool> quit{false}, idle{false}, hang{false}, wrong{false};
	std::atomic<Phase> ph{Phase::Searching};
	std::atomic<int> code{0}, entered{-1};
	std::atomic<double> rate{0};
	std::mutex m, pm, sm;
	std::vector<Found> list;
	std::string want, now_ip, why;
	McOptions opt{0, 30, 0, 0, 1, {0, 0, 0}};
	std::atomic<bool> opt_new{false};
	McStatus st{};
	intptr_t sock = -1;
	std::thread t1, t2;

	struct Screen {
		int cols = 0;
		bool half = false;
		std::vector<uint8_t> y, cb, cr;              // as they lie in the 3DS: a line is a column of the screen
		std::vector<uint32_t> px, shown;
		uint32_t serial = 0;
	} sc[2];
};
double now_s();
