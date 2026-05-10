#include "config.h"
#include <fstream>
#include <iostream>

static std::string trim(const std::string &s){
    const size_t begin = s.find_first_not_of(" \t\r\n");
    if(begin == std::string::npos) {
        return "";
    }

    const size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(begin, end - begin + 1);
}

Config load_config(const std::string &path){
    Config c;
    std::ifstream in(path);
    if(!in) {
        std::cerr << "config not found, using defaults\n";
        return c;
    }

    std::string line;
    while(std::getline(in, line)) {
        const size_t hash = line.find('#');
        if(hash != std::string::npos) {
            line = line.substr(0, hash);
        }

        const size_t eq = line.find('=');
        if(eq == std::string::npos) {
            continue;
        }

        const std::string key = trim(line.substr(0, eq));
        std::string value = trim(line.substr(eq + 1));
        if(value.size() > 1 && value.front() == '"' && value.back() == '"') {
            value = value.substr(1, value.size() - 2);
        }

        try {
            if(key == "image_width") c.image_width = std::stoi(value);
            else if(key == "image_height") c.image_height = std::stoi(value);
            else if(key == "terrain_size") c.terrain_size = std::stoi(value);
            else if(key == "noise_scale") c.noise_scale = std::stof(value);
            else if(key == "detail_scale") c.detail_scale = std::stof(value);
            else if(key == "detail_weight") c.detail_weight = std::stof(value);
            else if(key == "octaves") c.octaves = std::stoi(value);
            else if(key == "persistence") c.persistence = std::stof(value);
            else if(key == "lacunarity") c.lacunarity = std::stof(value);
            else if(key == "height_amplitude") c.height_amplitude = std::stof(value);
            else if(key == "mountain_power") c.mountain_power = std::stof(value);
            else if(key == "mountain_blend") c.mountain_blend = std::stof(value);
            else if(key == "height_contrast") c.height_contrast = std::stof(value);
            else if(key == "water_level") c.water_level = std::stof(value);
            else if(key == "snow_level") c.snow_level = std::stof(value);
            else if(key == "seed") c.seed = static_cast<unsigned int>(std::stoul(value));
            else if(key == "light_dir_x") c.light_dir_x = std::stof(value);
            else if(key == "light_dir_y") c.light_dir_y = std::stof(value);
            else if(key == "light_dir_z") c.light_dir_z = std::stof(value);
            else if(key == "ambient") c.ambient = std::stof(value);
            else if(key == "diffuse") c.diffuse = std::stof(value);
            else if(key == "specular") c.specular = std::stof(value);
            else if(key == "shadow_strength") c.shadow_strength = std::stof(value);
            else if(key == "camera_start_x_ratio") c.camera_start_x_ratio = std::stof(value);
            else if(key == "camera_start_y_ratio") c.camera_start_y_ratio = std::stof(value);
            else if(key == "camera_start_z_ratio") c.camera_start_z_ratio = std::stof(value);
            else if(key == "camera_yaw") c.camera_yaw = std::stof(value);
            else if(key == "camera_pitch") c.camera_pitch = std::stof(value);
            else if(key == "camera_fov") c.camera_fov = std::stof(value);
            else if(key == "camera_move_speed") c.camera_move_speed = std::stof(value);
            else if(key == "camera_sprint_multiplier") c.camera_sprint_multiplier = std::stof(value);
            else if(key == "camera_mouse_sensitivity") c.camera_mouse_sensitivity = std::stof(value);
        } catch(...) {
        }
    }

    return c;
}
