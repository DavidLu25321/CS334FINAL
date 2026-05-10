#include "config.h"
#include "gl_display.h"

#include <iostream>
#include <string>
int main(int argc, char **argv) {
    std::string cfgpath = "configs/config.toml";
    if(argc > 1) {
        cfgpath = argv[1];
    }

    Config cfg = load_config(cfgpath);

    if(!init_glfw_and_gl("Procedural Terrain", cfg.image_width, cfg.image_height)) {
        std::cerr << "init failed\n";
        return 1;
    }

    clear_window_close_request();

    build_terrain_gpu(cfg);

    render_terrain_frame_gpu(cfg);

    while(!window_should_close()) {
        build_terrain_gpu(cfg);
        render_terrain_frame_gpu(cfg);
        poll_events();
    }

    cleanup_gl();
    return 0;
}
