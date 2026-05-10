#include "gl_display.h"

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <iostream>
#include <algorithm>
#include <cmath>
#include <string>

namespace {

GLFWwindow *g_window = nullptr;
GLuint g_quad_vao = 0;
GLuint g_quad_vbo = 0;
GLuint g_height_texture = 0;
GLuint g_height_fbo = 0;
GLuint g_height_program = 0;
GLuint g_scene_program = 0;
int g_height_size = 0;
bool g_camera_initialized = false;
Config g_active_config;

constexpr float kMinPitchDegrees = -89.0f;
constexpr float kMaxPitchDegrees = 89.0f;
constexpr float kMaxDeltaTime = 0.05f;
constexpr float kStartupCloseIgnoreSeconds = 0.5f;
constexpr float kChunkStepRatio = 0.5f;
constexpr float kChunkOriginEpsilon = 0.01f;

glm::vec3 g_camera_pos(0.0f, 0.0f, 0.0f);
float g_camera_yaw = -95.0f;
float g_camera_pitch = -18.0f;
double g_last_frame_time = 0.0;
double g_start_time = 0.0;
double g_last_mouse_x = 0.0;
double g_last_mouse_y = 0.0;
bool g_first_mouse_sample = true;
bool g_force_close_requested = false;

std::string g_window_title_base;
int g_fps_frame_count = 0;
double g_fps_last_time = 0.0;

glm::vec2 g_terrain_origin_world(0.0f, 0.0f);
bool g_terrain_origin_initialized = false;

glm::vec3 camera_forward() {
    const float yaw_rad = glm::radians(g_camera_yaw);
    const float pitch_rad = glm::radians(g_camera_pitch);
    glm::vec3 forward;
    forward.x = std::cos(yaw_rad) * std::cos(pitch_rad);
    forward.y = std::sin(pitch_rad);
    forward.z = std::sin(yaw_rad) * std::cos(pitch_rad);
    return glm::normalize(forward);
}

glm::vec3 camera_right() {
    return glm::normalize(glm::cross(camera_forward(), glm::vec3(0.0f, 1.0f, 0.0f)));
}

void mouse_callback(GLFWwindow *, double xpos, double ypos) {
    if (g_first_mouse_sample) {
        g_last_mouse_x = xpos;
        g_last_mouse_y = ypos;
        g_first_mouse_sample = false;
        return;
    }

    const float delta_x = static_cast<float>(xpos - g_last_mouse_x);
    const float delta_y = static_cast<float>(g_last_mouse_y - ypos);
    g_last_mouse_x = xpos;
    g_last_mouse_y = ypos;

    const float sensitivity = g_active_config.camera_mouse_sensitivity;
    g_camera_yaw += delta_x * sensitivity;
    g_camera_pitch += delta_y * sensitivity;
    g_camera_pitch = std::clamp(g_camera_pitch, kMinPitchDegrees, kMaxPitchDegrees);
}

void update_camera_controls() {
    if (!g_window || !g_camera_initialized) {
        return;
    }

    const double now = glfwGetTime();
    float dt = static_cast<float>(now - g_last_frame_time);
    g_last_frame_time = now;
    if (dt < 0.0f) {
        dt = 0.0f;
    }
    dt = std::min(dt, kMaxDeltaTime);

    float move_speed = g_active_config.camera_move_speed * dt;
    if (glfwGetKey(g_window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) {
        move_speed *= g_active_config.camera_sprint_multiplier;
    }

    const glm::vec3 forward = camera_forward();
    const glm::vec3 right = camera_right();
    const glm::vec3 world_up(0.0f, 1.0f, 0.0f);

    if (glfwGetKey(g_window, GLFW_KEY_W) == GLFW_PRESS) g_camera_pos += forward * move_speed;
    if (glfwGetKey(g_window, GLFW_KEY_S) == GLFW_PRESS) g_camera_pos -= forward * move_speed;
    if (glfwGetKey(g_window, GLFW_KEY_A) == GLFW_PRESS) g_camera_pos -= right * move_speed;
    if (glfwGetKey(g_window, GLFW_KEY_D) == GLFW_PRESS) g_camera_pos += right * move_speed;
    if (glfwGetKey(g_window, GLFW_KEY_SPACE) == GLFW_PRESS) g_camera_pos += world_up * move_speed;
    if (glfwGetKey(g_window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) g_camera_pos -= world_up * move_speed;
}

const char *kQuadVertexShader = R"GLSL(
#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUV;
out vec2 vUV;
void main() {
    vUV = aUV;
    gl_Position = vec4(aPos, 0.0, 1.0);
}
)GLSL";

const char *kHeightFragmentShader = R"GLSL(
#version 330 core
in vec2 vUV;
out vec4 FragColor;

uniform float terrainSize;
uniform vec2 terrainOrigin;
uniform float noiseScale;
uniform float detailScale;
uniform float detailWeight;
uniform int octaves;
uniform float persistence;
uniform float lacunarity;
uniform float heightAmplitude;
uniform float mountainPower;
uniform float mountainBlend;
uniform float heightContrast;
uniform float waterLevel;
uniform float snowLevel;
uniform float seedValue;

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7)) + seedValue * 19.19) * 43758.5453123);
}

float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);

    float a = hash(i);
    float b = hash(i + vec2(1.0, 0.0));
    float c = hash(i + vec2(0.0, 1.0));
    float d = hash(i + vec2(1.0, 1.0));

    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y) * 2.0 - 1.0;
}

float fbm(vec2 p, float startSeed) {
    float total = 0.0;
    float amplitude = 1.0;
    float frequency = 1.0;
    float maxValue = 0.0;

    for (int i = 0; i < 12; ++i) {
        if (i >= octaves) {
            break;
        }

        vec2 offset = vec2(startSeed * 0.73 + float(i) * 11.3, startSeed * 1.21 - float(i) * 7.9);
        total += noise(p * frequency + offset) * amplitude;
        maxValue += amplitude;
        amplitude *= persistence;
        frequency *= lacunarity;
    }

    return total / maxValue;
}

void main() {
    vec2 p = terrainOrigin + vUV * terrainSize;
    vec2 baseUv = p / terrainSize;

    float continental = fbm(baseUv * noiseScale, seedValue) * 0.5 + 0.5;
    continental = smoothstep(0.10, 0.90, continental);

    float ridgeSource = fbm(baseUv * (noiseScale * 1.4), seedValue + 19.0) * 0.5 + 0.5;
    float ridged = pow(clamp(1.0 - abs(ridgeSource * 2.0 - 1.0), 0.0, 1.0), mountainPower);

    float mountainMask = smoothstep(0.38, 0.86, continental);
    float height = mix(continental, 0.15 + ridged * 0.85, mountainMask * mountainBlend);

    float detail = fbm(baseUv * detailScale, seedValue + 33.0) * 0.5 + 0.5;
    height += (detail - 0.5) * detailWeight * 0.65;
    height = clamp(height, 0.0, 1.0);
    height = smoothstep(0.02, 0.98, height);
    height = clamp((height - 0.5) * heightContrast + 0.5, 0.0, 1.0);
    height = smoothstep(waterLevel, 1.0, height);
    height = pow(height, 1.15);
    height *= heightAmplitude;

    FragColor = vec4(height, 0.0, 0.0, 1.0);
}
)GLSL";

const char *kSceneFragmentShader = R"GLSL(
#version 330 core
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D heightTex;
uniform vec2 imageSize;
uniform float terrainSize;
uniform vec2 terrainOrigin;
uniform vec3 camPos;
uniform vec3 camLookAt;
uniform float fovDegrees;
uniform vec3 lightDir;
uniform float ambientTerm;
uniform float diffuseTerm;
uniform float specularTerm;
uniform float shadowStrength;
uniform float maxHeight;
uniform float waterLevel;
uniform float snowLevel;

const int RAY_MARCH_STEPS = 1024;
const float RAY_MARCH_STEP = 0.75;

float sampleHeight(vec2 p) {
    vec2 local = p - terrainOrigin;
    if (local.x < 0.0 || local.y < 0.0 || local.x >= terrainSize - 1.0 || local.y >= terrainSize - 1.0) {
        return -1e9;
    }

    vec2 uv = local / terrainSize;
    return texture(heightTex, uv).r;
}

vec3 estimateNormal(vec2 p) {
    float hL = sampleHeight(p - vec2(1.0, 0.0));
    float hR = sampleHeight(p + vec2(1.0, 0.0));
    float hD = sampleHeight(p - vec2(0.0, 1.0));
    float hU = sampleHeight(p + vec2(0.0, 1.0));

    vec3 n = vec3(hL - hR, 2.0, hD - hU);
    return normalize(n);
}

bool rayTerrainHit(vec3 ro, vec3 rd, out float hitT, out vec3 hitN) {
    float tMin = 0.0;
    float tMax = 1e9;

    if (abs(rd.x) > 1e-6) {
        float tx1 = (terrainOrigin.x - ro.x) / rd.x;
        float tx2 = ((terrainOrigin.x + terrainSize) - ro.x) / rd.x;
        tMin = max(tMin, min(tx1, tx2));
        tMax = min(tMax, max(tx1, tx2));
    } else if (ro.x < terrainOrigin.x || ro.x >= (terrainOrigin.x + terrainSize)) {
        return false;
    }

    if (abs(rd.z) > 1e-6) {
        float tz1 = (terrainOrigin.y - ro.z) / rd.z;
        float tz2 = ((terrainOrigin.y + terrainSize) - ro.z) / rd.z;
        tMin = max(tMin, min(tz1, tz2));
        tMax = min(tMax, max(tz1, tz2));
    } else if (ro.z < terrainOrigin.y || ro.z >= (terrainOrigin.y + terrainSize)) {
        return false;
    }

    if (tMax <= tMin) {
        return false;
    }

    float stepT = RAY_MARCH_STEP;
    float prevT = tMin;
    for (int i = 0; i < RAY_MARCH_STEPS; ++i) {
        float tt = tMin + float(i) * stepT;
        if (tt > tMax) {
            break;
        }

        vec3 p = ro + rd * tt;
        float h = sampleHeight(p.xz);
        if (h != -1e9 && p.y <= h) {
            float lo = prevT;
            float hi = tt;
            for (int j = 0; j < 6; ++j) {
                float mid = 0.5 * (lo + hi);
                vec3 mp = ro + rd * mid;
                float mh = sampleHeight(mp.xz);
                if (mp.y <= mh) {
                    hi = mid;
                } else {
                    lo = mid;
                }
            }
            hitT = 0.5 * (lo + hi);
            vec3 hp = ro + rd * hitT;
            hitN = estimateNormal(hp.xz);
            return true;
        }

        prevT = tt;
    }

    return false;
}

bool shadowHit(vec3 origin, vec3 dir) {
    float tMin = 0.0;
    float tMax = 1e9;

    if (abs(dir.x) > 1e-6) {
        float tx1 = (terrainOrigin.x - origin.x) / dir.x;
        float tx2 = ((terrainOrigin.x + terrainSize) - origin.x) / dir.x;
        tMin = max(tMin, min(tx1, tx2));
        tMax = min(tMax, max(tx1, tx2));
    } else if (origin.x < terrainOrigin.x || origin.x >= (terrainOrigin.x + terrainSize)) {
        return false;
    }

    if (abs(dir.z) > 1e-6) {
        float tz1 = (terrainOrigin.y - origin.z) / dir.z;
        float tz2 = ((terrainOrigin.y + terrainSize) - origin.z) / dir.z;
        tMin = max(tMin, min(tz1, tz2));
        tMax = min(tMax, max(tz1, tz2));
    } else if (origin.z < terrainOrigin.y || origin.z >= (terrainOrigin.y + terrainSize)) {
        return false;
    }

    if (tMax <= tMin) {
        return false;
    }

    float stepT = RAY_MARCH_STEP;
    for (int i = 0; i < RAY_MARCH_STEPS; ++i) {
        float tt = tMin + float(i) * stepT;
        if (tt > tMax) {
            break;
        }

        vec3 p = origin + dir * tt;
        float h = sampleHeight(p.xz);
        if (h != -1e9 && p.y <= h) {
            return true;
        }
    }

    return false;
}

vec3 terrainColor(vec3 pos, vec3 normal, vec3 viewDir) {
    vec3 sun = normalize(lightDir);
    float diffuse = max(dot(normal, -sun), 0.0);
    bool blocked = shadowHit(pos + normal * 0.03, -sun);
    float shadowTerm = blocked ? shadowStrength : 1.0;

    float heightRatio = clamp(pos.y / max(maxHeight, 1.0), 0.0, 1.0);
    float slope = clamp(1.0 - normal.y, 0.0, 1.0);

    vec3 grass = vec3(0.18, 0.46, 0.16);
    vec3 dirt = vec3(0.38, 0.29, 0.19);
    vec3 rock = vec3(0.48, 0.47, 0.44);
    vec3 snow = vec3(0.94, 0.95, 0.97);
    vec3 water = vec3(0.10, 0.24, 0.46);

    vec3 albedo = mix(water, grass, smoothstep(waterLevel, waterLevel + 0.06, heightRatio));
    albedo = mix(albedo, dirt, smoothstep(0.18, 0.42, heightRatio));
    albedo = mix(albedo, rock, smoothstep(0.50, 0.78, heightRatio));
    albedo = mix(albedo, snow, smoothstep(snowLevel, 1.0, heightRatio));
    albedo = mix(albedo, rock, smoothstep(0.35, 0.85, slope));

    float specular = pow(max(dot(normalize(viewDir), reflect(sun, normal)), 0.0), 24.0) * specularTerm;
    vec3 color = albedo * (ambientTerm + diffuseTerm * diffuse * shadowTerm);
    color += vec3(specular);
    return clamp(color, 0.0, 1.0);
}

void main() {
    vec2 screen = vUV * 2.0 - 1.0;
    float aspect = imageSize.x / imageSize.y;
    float fovScale = tan(radians(fovDegrees) * 0.5);

    vec3 forward = normalize(camLookAt - camPos);
    vec3 right = normalize(cross(forward, vec3(0.0, 1.0, 0.0)));
    vec3 up = cross(right, forward);
    vec3 rayDir = normalize(forward + right * screen.x * aspect * fovScale + up * screen.y * fovScale);

    float hitT = 0.0;
    vec3 hitN = vec3(0.0, 1.0, 0.0);
    if (rayTerrainHit(camPos, rayDir, hitT, hitN)) {
        vec3 hitPos = camPos + rayDir * hitT;
        FragColor = vec4(terrainColor(hitPos, hitN, -rayDir), 1.0);
        return;
    }

    vec3 skyTop = vec3(0.45, 0.67, 0.92);
    vec3 skyBottom = vec3(0.88, 0.94, 1.0);
    float t = clamp(0.5 * (rayDir.y + 1.0), 0.0, 1.0);
    FragColor = vec4(mix(skyBottom, skyTop, t), 1.0);
}
)GLSL";

GLuint compileShader(GLenum type, const char *source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetShaderInfoLog(shader, 2048, nullptr, log);
        std::cerr << log << '\n';
    }

    return shader;
}

GLuint linkProgram(const char *vertexSource, const char *fragmentSource) {
    GLuint vertexShader = compileShader(GL_VERTEX_SHADER, vertexSource);
    GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentSource);

    GLuint program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    return program;
}

void setUniform1f(GLuint program, const char *name, float value) {
    glUniform1f(glGetUniformLocation(program, name), value);
}

void setUniform1i(GLuint program, const char *name, int value) {
    glUniform1i(glGetUniformLocation(program, name), value);
}

void setUniform2f(GLuint program, const char *name, float x, float y) {
    glUniform2f(glGetUniformLocation(program, name), x, y);
}

void setUniform3f(GLuint program, const char *name, float x, float y, float z) {
    glUniform3f(glGetUniformLocation(program, name), x, y, z);
}

}

bool init_glfw_and_gl(const char *title, int width, int height) {
    if (!glfwInit()) {
        return false;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    g_window = glfwCreateWindow(width, height, title, nullptr, nullptr);
    if (!g_window) {
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(g_window);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "failed to load glad\n";
        return false;
    }

    glfwSwapInterval(1);
    glfwSetWindowShouldClose(g_window, GLFW_FALSE);
    glfwSetInputMode(g_window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwSetCursorPosCallback(g_window, mouse_callback);
    glfwShowWindow(g_window);
    glfwFocusWindow(g_window);
    g_window_title_base = title;
    g_last_frame_time = glfwGetTime();
    g_start_time = g_last_frame_time;
    g_fps_last_time = g_last_frame_time;
    g_fps_frame_count = 0;

    const float quad[] = {
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f, -1.0f, 1.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
        -1.0f,  1.0f, 0.0f, 1.0f,
    };

    glGenVertexArrays(1, &g_quad_vao);
    glBindVertexArray(g_quad_vao);

    glGenBuffers(1, &g_quad_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, g_quad_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)(2 * sizeof(float)));

    g_height_program = linkProgram(kQuadVertexShader, kHeightFragmentShader);
    g_scene_program = linkProgram(kQuadVertexShader, kSceneFragmentShader);

    glGenTextures(1, &g_height_texture);
    glBindTexture(GL_TEXTURE_2D, g_height_texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenFramebuffers(1, &g_height_fbo);
    return true;
}

void build_terrain_gpu(const Config &config) {
    if (!g_window) {
        return;
    }

    g_active_config = config;

    if (g_height_size != config.terrain_size) {
        glBindTexture(GL_TEXTURE_2D, g_height_texture);
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_R32F,
            config.terrain_size,
            config.terrain_size,
            0,
            GL_RED,
            GL_FLOAT,
            nullptr);
        g_height_size = config.terrain_size;
    }

    if (!g_camera_initialized) {
        g_camera_pos = glm::vec3(
            config.terrain_size * config.camera_start_x_ratio,
            config.height_amplitude * config.camera_start_y_ratio,
            config.terrain_size * config.camera_start_z_ratio);
        g_camera_yaw = config.camera_yaw;
        g_camera_pitch = config.camera_pitch;
        g_camera_initialized = true;
    }

    const float chunk_step = std::max(8.0f, config.terrain_size * kChunkStepRatio);
    const float desired_origin_x = std::floor((g_camera_pos.x - config.terrain_size * 0.5f) / chunk_step) * chunk_step;
    const float desired_origin_z = std::floor((g_camera_pos.z - config.terrain_size * 0.5f) / chunk_step) * chunk_step;
    const glm::vec2 desired_origin(desired_origin_x, desired_origin_z);

    const bool should_rebuild =
        !g_terrain_origin_initialized ||
        std::abs(desired_origin.x - g_terrain_origin_world.x) > kChunkOriginEpsilon ||
        std::abs(desired_origin.y - g_terrain_origin_world.y) > kChunkOriginEpsilon;

    if (!should_rebuild) {
        return;
    }

    g_terrain_origin_world = desired_origin;
    g_terrain_origin_initialized = true;

    glBindFramebuffer(GL_FRAMEBUFFER, g_height_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_height_texture, 0);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "height framebuffer incomplete\n";
    }

    glViewport(0, 0, config.terrain_size, config.terrain_size);
    glUseProgram(g_height_program);
    setUniform1f(g_height_program, "terrainSize", (float)config.terrain_size);
    setUniform2f(g_height_program, "terrainOrigin", g_terrain_origin_world.x, g_terrain_origin_world.y);
    setUniform1f(g_height_program, "noiseScale", config.noise_scale);
    setUniform1f(g_height_program, "detailScale", config.detail_scale);
    setUniform1f(g_height_program, "detailWeight", config.detail_weight);
    setUniform1i(g_height_program, "octaves", config.octaves);
    setUniform1f(g_height_program, "persistence", config.persistence);
    setUniform1f(g_height_program, "lacunarity", config.lacunarity);
    setUniform1f(g_height_program, "heightAmplitude", config.height_amplitude);
    setUniform1f(g_height_program, "mountainPower", config.mountain_power);
    setUniform1f(g_height_program, "mountainBlend", config.mountain_blend);
    setUniform1f(g_height_program, "heightContrast", config.height_contrast);
    setUniform1f(g_height_program, "waterLevel", config.water_level);
    setUniform1f(g_height_program, "snowLevel", config.snow_level);
    setUniform1f(g_height_program, "seedValue", (float)config.seed);

    glBindVertexArray(g_quad_vao);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void render_terrain_frame_gpu(const Config &config) {
    if (!g_window) {
        return;
    }

    int framebufferWidth = config.image_width;
    int framebufferHeight = config.image_height;
    glfwGetFramebufferSize(g_window, &framebufferWidth, &framebufferHeight);
    if (framebufferWidth <= 0 || framebufferHeight <= 0) {
        framebufferWidth = config.image_width;
        framebufferHeight = config.image_height;
    }

    glViewport(0, 0, framebufferWidth, framebufferHeight);
    glClearColor(0.45f, 0.65f, 0.89f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glUseProgram(g_scene_program);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g_height_texture);
    setUniform1i(g_scene_program, "heightTex", 0);
    setUniform2f(g_scene_program, "imageSize", (float)framebufferWidth, (float)framebufferHeight);
    setUniform1f(g_scene_program, "terrainSize", (float)config.terrain_size);
    setUniform2f(g_scene_program, "terrainOrigin", g_terrain_origin_world.x, g_terrain_origin_world.y);
    const glm::vec3 forward = camera_forward();
    const glm::vec3 look_at = g_camera_pos + forward;
    setUniform3f(g_scene_program, "camPos", g_camera_pos.x, g_camera_pos.y, g_camera_pos.z);
    setUniform3f(g_scene_program, "camLookAt", look_at.x, look_at.y, look_at.z);
    setUniform1f(g_scene_program, "fovDegrees", config.camera_fov);
    setUniform3f(g_scene_program, "lightDir", config.light_dir_x, config.light_dir_y, config.light_dir_z);
    setUniform1f(g_scene_program, "ambientTerm", config.ambient);
    setUniform1f(g_scene_program, "diffuseTerm", config.diffuse);
    setUniform1f(g_scene_program, "specularTerm", config.specular);
    setUniform1f(g_scene_program, "shadowStrength", config.shadow_strength);
    setUniform1f(g_scene_program, "maxHeight", config.height_amplitude);
    setUniform1f(g_scene_program, "waterLevel", config.water_level);
    setUniform1f(g_scene_program, "snowLevel", config.snow_level);

    glBindVertexArray(g_quad_vao);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
    glfwSwapBuffers(g_window);
}

void poll_events() {
    glfwPollEvents();
    if (g_window && glfwGetKey(g_window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
        g_force_close_requested = true;
        glfwSetWindowShouldClose(g_window, GLFW_TRUE);
    }

    if (g_window) {
        const double now = glfwGetTime();
        ++g_fps_frame_count;
        const double elapsed = now - g_fps_last_time;
        if (elapsed >= 1.0) {
            const double fps = static_cast<double>(g_fps_frame_count) / elapsed;
            g_fps_last_time = now;
            g_fps_frame_count = 0;
            const std::string title = g_window_title_base + " | " + std::to_string(static_cast<int>(fps + 0.5)) + " FPS";
            glfwSetWindowTitle(g_window, title.c_str());
        }
    }

    update_camera_controls();
}

bool window_should_close() {
    if (!g_window) {
        return true;
    }

    if (!g_force_close_requested && (glfwGetTime() - g_start_time) < kStartupCloseIgnoreSeconds) {
        if (glfwWindowShouldClose(g_window)) {
            glfwSetWindowShouldClose(g_window, GLFW_FALSE);
        }
        return false;
    }

    return glfwWindowShouldClose(g_window);
}

void clear_window_close_request() {
    if (g_window) {
        g_force_close_requested = false;
        glfwSetWindowShouldClose(g_window, GLFW_FALSE);
    }
}

void cleanup_gl() {
    if (g_height_fbo) {
        glDeleteFramebuffers(1, &g_height_fbo);
        g_height_fbo = 0;
    }
    if (g_height_texture) {
        glDeleteTextures(1, &g_height_texture);
        g_height_texture = 0;
    }
    if (g_scene_program) {
        glDeleteProgram(g_scene_program);
        g_scene_program = 0;
    }
    if (g_height_program) {
        glDeleteProgram(g_height_program);
        g_height_program = 0;
    }
    if (g_quad_vbo) {
        glDeleteBuffers(1, &g_quad_vbo);
        g_quad_vbo = 0;
    }
    if (g_quad_vao) {
        glDeleteVertexArrays(1, &g_quad_vao);
        g_quad_vao = 0;
    }
    if (g_window) {
        glfwDestroyWindow(g_window);
        g_window = nullptr;
    }
    glfwTerminate();
}
