#pragma once
#include <3ds.h>
void net_init(int code);
void net_code(int code);
void net_allow(bool yes);                // false: drop the viewer and take no new one (lid closed, power-off)
int  net_state(void);                    // 0 no Wi-Fi, 1 waiting, 2 streaming
u32  net_ip(void);
void net_title(u64 tid);                 // for the viewer's display
void net_app_open(bool yes);             // the Mooncast app is in front: it must hide its address and code first
