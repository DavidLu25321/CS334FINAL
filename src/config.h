#pragma once
#include <string>

struct Config {
    int image_width = 1280;
    int image_height = 720;
    int terrain_size = 1024;
    float noise_scale = 1.35f;
    float detail_scale = 6.2f;
    float detail_weight = 0.09f;
    int octaves = 5;
    float persistence = 0.47f;
    float lacunarity = 1.95f;
    float height_amplitude = 52.0f;
    float mountain_power = 1.55f;
    float mountain_blend = 0.68f;
    float height_contrast = 1.22f;
    float water_level = 0.14f;
    float snow_level = 0.80f;
    unsigned int seed = 1337;
    float light_dir_x = -0.4f;
    float light_dir_y = -1.0f;
    float light_dir_z = -0.25f;
    float ambient = 0.28f;
    float diffuse = 0.88f;
    float specular = 0.08f;
    float shadow_strength = 0.62f;

    float camera_start_x_ratio = 0.15f;
    float camera_start_y_ratio = 1.30f;
    float camera_start_z_ratio = 1.05f;
    float camera_yaw = -72.0f;
    float camera_pitch = -16.0f;
    float camera_fov = 60.0f;
    float camera_move_speed = 80.0f;
    float camera_sprint_multiplier = 2.5f;
    float camera_mouse_sensitivity = 0.10f;
};

Config load_config(const std::string &path);
