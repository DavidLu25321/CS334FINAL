#pragma once

#include "config.h"

bool init_glfw_and_gl(const char *title, int width, int height);
void build_terrain_gpu(const Config &config);
void render_terrain_frame_gpu(const Config &config);
void poll_events();
bool window_should_close();
void clear_window_close_request();
void cleanup_gl();
