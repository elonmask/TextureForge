#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_RESIZE_IMPLEMENTATION

#include "stb_image.h"
#include "stb_image_write.h"
#include "stb_image_resize2.h"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <stdio.h>
#include <vector>
#include <string>
#include <filesystem>
#include <algorithm>
#include <iostream>
#include <thread>
#include <future>
#include <mutex>

#define GL_SILENCE_DEPRECATION
#include <GLFW/glfw3.h> // Will drag system OpenGL headers

namespace fs = std::filesystem;

struct TextureEntry {
    std::string path;
    uintmax_t size;
    int width;
    int height;
    int channels;
    bool selected;
};

struct ScanResult {
    std::vector<TextureEntry> textures;
    std::string message;
};

static void glfw_error_callback(int error, const char* description)
{
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

// Simple helper to format bytes
std::string format_size(uintmax_t bytes) {
    if (bytes < 1024) return std::to_string(bytes) + " B";
    if (bytes < 1024 * 1024) return std::to_string(bytes / 1024) + " KB";
    return std::to_string(bytes / (1024 * 1024)) + " MB";
}

int main(int, char**)
{
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit())
        return 1;

    // Decide GL+GLSL versions
#if defined(IMGUI_IMPL_OPENGL_ES2)
    const char* glsl_version = "#version 100";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
#elif defined(__APPLE__)
    const char* glsl_version = "#version 150";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#else
    const char* glsl_version = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#endif

    GLFWwindow* window = glfwCreateWindow(1280, 720, "TextureForge - Resizer", nullptr, nullptr);
    if (window == nullptr)
        return 1;
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    ImGui::StyleColorsDark();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glsl_version);

    // Application State
    char root_dir[1024] = ".";
    int size_threshold_kb = 1024; // 1MB default
    int pot_divisor = 2; // Power of two divisor
    std::vector<TextureEntry> large_textures;
    std::string status_message = "Ready";
    bool is_scanning = false;
    bool is_processing = false;
    
    std::future<ScanResult> scan_future;
    
    // Main loop
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();

        // Handle Scan Future
        if (is_scanning && scan_future.valid()) {
            if (scan_future.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
                ScanResult result = scan_future.get();
                large_textures = std::move(result.textures);
                status_message = result.message;
                is_scanning = false;
            }
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // Main Window
        {
            ImGui::Begin("Texture Resizer");

            // Input Section
            ImGui::Text("Settings");
            ImGui::InputText("Root Directory", root_dir, IM_ARRAYSIZE(root_dir));
            ImGui::InputInt("Size Threshold (KB)", &size_threshold_kb);
            if (size_threshold_kb < 0) size_threshold_kb = 0;

            if (ImGui::Button("Scan for Textures") && !is_scanning) {
                large_textures.clear();
                status_message = "Scanning...";
                is_scanning = true;
                
                std::string path_to_scan = root_dir;
                uintmax_t threshold = (uintmax_t)size_threshold_kb * 1024;

                scan_future = std::async(std::launch::async, [path_to_scan, threshold]() {
                    ScanResult res;
                    try {
                        if (fs::exists(path_to_scan) && fs::is_directory(path_to_scan)) {
                            for (const auto& entry : fs::recursive_directory_iterator(path_to_scan)) {
                                if (entry.is_regular_file()) {
                                    uintmax_t size = entry.file_size();
                                    if (size > threshold) {
                                        std::string ext = entry.path().extension().string();
                                        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
                                        if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".tga" || ext == ".bmp" || ext == ".tif" || ext == ".tiff") {
                                            int w, h, c;
                                            if (stbi_info(entry.path().string().c_str(), &w, &h, &c)) {
                                                res.textures.push_back({entry.path().string(), size, w, h, c, true});
                                            }
                                        }
                                    }
                                }
                            }
                            res.message = "Scan complete. Found " + std::to_string(res.textures.size()) + " files.";
                        } else {
                             res.message = "Error: Invalid directory.";
                        }
                    } catch (const fs::filesystem_error& e) {
                        res.message = std::string("Error: ") + e.what();
                    }
                    return res;
                });
            }

            ImGui::Separator();

            // List Section
            ImGui::Text("Found Textures (%zu)", large_textures.size());
            
            if (ImGui::BeginTable("TextureTable", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, ImVec2(0, 300))) {
                ImGui::TableSetupColumn("Select", ImGuiTableColumnFlags_WidthFixed, 50.0f);
                ImGui::TableSetupColumn("Path");
                ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, 80.0f);
                ImGui::TableSetupColumn("Resolution", ImGuiTableColumnFlags_WidthFixed, 100.0f);
                ImGui::TableSetupColumn("Ch", ImGuiTableColumnFlags_WidthFixed, 30.0f);
                ImGui::TableHeadersRow();

                for (auto& tex : large_textures) {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::Checkbox(("##" + tex.path).c_str(), &tex.selected);
                    
                    ImGui::TableSetColumnIndex(1);
                    ImGui::TextUnformatted(tex.path.c_str());

                    ImGui::TableSetColumnIndex(2);
                    ImGui::TextUnformatted(format_size(tex.size).c_str());

                    ImGui::TableSetColumnIndex(3);
                    ImGui::Text("%dx%d", tex.width, tex.height);

                    ImGui::TableSetColumnIndex(4);
                    ImGui::Text("%d", tex.channels);
                }
                ImGui::EndTable();
            }

            ImGui::Separator();

            // Action Section
            ImGui::Text("Resize Options");
            const char* divisors[] = { "2", "4", "8", "16", "32" };
            static int divisor_idx = 0; // 2
            if (ImGui::Combo("Resolution Divisor", &divisor_idx, divisors, IM_ARRAYSIZE(divisors))) {
                pot_divisor = std::stoi(divisors[divisor_idx]);
            }
            
            if (ImGui::Button("Process Selected Files")) {
                int processed_count = 0;
                int error_count = 0;
                is_processing = true;

                for (const auto& tex : large_textures) {
                    if (!tex.selected) continue;

                    int w, h, c;
                    unsigned char* data = stbi_load(tex.path.c_str(), &w, &h, &c, 0);
                    if (data) {
                        int new_w = w / pot_divisor;
                        int new_h = h / pot_divisor;
                        if (new_w < 1) new_w = 1;
                        if (new_h < 1) new_h = 1;

                        unsigned char* resized_data = (unsigned char*)malloc(new_w * new_h * c);
                        
                        // stbir_resize_uint8_srgb(const unsigned char *input_pixels, int input_w, int input_h, int input_stride_in_bytes, unsigned char *output_pixels, int output_w, int output_h, int output_stride_in_bytes, int num_channels, int alpha_channel, int flags);
                        stbir_resize_uint8_linear(data, w, h, 0, resized_data, new_w, new_h, 0, (stbir_pixel_layout)c);

                        // Overwrite original file
                        int success = 0;
                        std::string ext = tex.path.substr(tex.path.find_last_of(".")); 
                        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

                        if (ext == ".png") {
                            success = stbi_write_png(tex.path.c_str(), new_w, new_h, c, resized_data, 0);
                        } else if (ext == ".jpg" || ext == ".jpeg") {
                            success = stbi_write_jpg(tex.path.c_str(), new_w, new_h, c, resized_data, 90); 
                        } else if (ext == ".tga") {
                            success = stbi_write_tga(tex.path.c_str(), new_w, new_h, c, resized_data);
                        } else if (ext == ".bmp") {
                            success = stbi_write_bmp(tex.path.c_str(), new_w, new_h, c, resized_data);
                        } else if (ext == ".tif" || ext == ".tiff") {
                            // STB does not support TIFF writing. 
                            // For now, we report an error or skip.
                            status_message = "Error: TIFF writing not supported yet.";
                            success = 0;
                        }

                        if (success) processed_count++;
                        else error_count++;

                        free(resized_data);
                        stbi_image_free(data);
                    } else {
                        error_count++;
                    }
                }
                
                status_message = "Processed " + std::to_string(processed_count) + " files. Errors: " + std::to_string(error_count);
                is_processing = false;
                
                // Clear list after processing (or refresh)
                large_textures.clear(); 
            }

            ImGui::Text("Status: %s", status_message.c_str());

            ImGui::End();
        }

        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        ImVec4 clear_color = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);
        glClearColor(clear_color.x, clear_color.y, clear_color.z, clear_color.w);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
        {
            GLFWwindow* backup_current_context = glfwGetCurrentContext();
            ImGui::UpdatePlatformWindows();
            ImGui::RenderPlatformWindowsDefault();
            glfwMakeContextCurrent(backup_current_context);
        }

        glfwSwapBuffers(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
