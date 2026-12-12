/* host.h - hooks only the PC test harness provides. */
#ifndef HOST_H
#define HOST_H
void host_frame_hook(int frame);          /* called by gfx_soft.c at the end of every frame */
int  be_soft_save_ppm(const char *path);
#endif
