#include "External/VkTemplate/VulkanContext.hpp"
#include "PreviewUniforms.hpp"
#include "Scene.hpp"
#include "Settings/ParametersController.hpp"
#include <imgui.h>

#include <cstdlib>
#include <cstdint>
#include <exception>
#include <iostream>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace {

constexpr const char* geometries[] = {"sphere", "bunny", "teapot", "quad"};
constexpr const char* brushTextures[] = {"stroke1", "stroke2", "stroke3", "stroke4", "stroke5"};

std::uint32_t stableSeed(std::string_view name) {
    std::uint32_t seed = 2166136261u;
    for (const unsigned char character : name) {
        seed = (seed ^ character) * 16777619u;
    }
    return seed;
}

const char* drawSettings(painterly::ParametersController& settings,
                         const std::string& geometryError, const std::string& deviceName) {
    ImGui::SetNextWindowPos(ImVec2(16.0f, 16.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(500.0f, 680.0f), ImGuiCond_Always);
    ImGui::Begin("Painterly settings");

    const char* requestedGeometry = nullptr;
    if (ImGui::BeginCombo("Geometry", settings.geometry.c_str())) {
        for (const char* geometry : geometries) {
            const bool active = settings.geometry == geometry;
            if (ImGui::Selectable(geometry, active) && !active) requestedGeometry = geometry;
            if (active) ImGui::SetItemDefaultFocus();
        }
        ImGui::Selectable("bounce (simulation unavailable)", false, ImGuiSelectableFlags_Disabled);
        ImGui::EndCombo();
    }
    if (!geometryError.empty()) ImGui::TextWrapped("%s", geometryError.c_str());
    ImGui::SliderFloat("Border", &settings.borderSize, 0.0f, 0.25f);
    ImGui::SliderFloat("Ambient", &settings.ambient, 0.0f, 1.0f);

    for (size_t i = 0; i < settings.layers.size(); ++i) {
        auto& layer = settings.layers[i];
        const std::string label = "Layer " + std::to_string(i + 1);
        if (ImGui::TreeNode(label.c_str())) {
            ImGui::Checkbox("Enabled", &layer.enabled);
            ImGui::SliderInt("Stroke count", &layer.strokeCount, 0, 15000);
            ImGui::SliderFloat("Stroke size", &layer.strokeSize, 0.04f, 0.4f);
            int brushIndex = 0;
            for (int brush = 0; brush < 5; ++brush) {
                if (layer.strokeTexture == brushTextures[brush]) brushIndex = brush;
            }
            if (ImGui::Combo("Brush texture", &brushIndex, brushTextures, 5)) {
                layer.strokeTexture = brushTextures[brushIndex];
            }
            ImGui::Checkbox("Rotate strokes", &layer.enableRotation);
            ImGui::SliderFloat("Curve", &layer.curveFactor, 0.0f, 2.0f);
            ImGui::SliderFloat2("Hue range", layer.hue.data(), 0.0f, 1.0f);
            ImGui::SliderFloat2("Saturation range", layer.saturation.data(), 0.0f, 1.0f);
            ImGui::SliderFloat2("Luminance range", layer.luminance.data(), 0.0f, 1.0f);
            ImGui::SliderFloat("Specular amount", &layer.specularIntensity, 0.0f, 10.0f);
            ImGui::SliderFloat("Specular power", &layer.specularPower, 0.0f, 10.0f);
            ImGui::SliderFloat("Specular minimum", &layer.specularMin, 0.0f, 10.0f);
            ImGui::SliderFloat("Specular fade", &layer.specularFadeIn, 0.0f, 5.0f);
            ImGui::TreePop();
        }
    }

    for (size_t i = 0; i < settings.lights.size(); ++i) {
        auto& light = settings.lights[i];
        const std::string label = "Light " + std::to_string(i + 1);
        if (ImGui::TreeNode(label.c_str())) {
            ImGui::Checkbox("Enabled", &light.enabled);
            ImGui::SliderFloat("Latitude", &light.latitudeDegrees, -90.0f, 90.0f);
            ImGui::SliderFloat("Longitude", &light.longitudeDegrees, -180.0f, 180.0f);
            ImGui::SliderFloat("Hue", &light.hue, 0.0f, 1.0f);
            ImGui::SliderFloat("Saturation", &light.saturation, 0.0f, 1.0f);
            ImGui::SliderFloat("Luminance", &light.luminance, 0.0f, 5.0f);
            ImGui::TreePop();
        }
    }

    ImGui::TextWrapped("OBJ preview uses Ambient, Lights, and Layer 1 specular amount and power.");
    ImGui::Separator();
    ImGui::Text("Running on: %s", deviceName.c_str());
    ImGui::End();
    return requestedGeometry;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 1 && (argc != 3 || std::string_view(argv[1]) != "--model")) {
        std::cerr << "Usage: VulkanPort [--model PATH.obj]\n";
        return EXIT_FAILURE;
    }
    try {
        constexpr uint32_t width = 1280, height = 720;
        const bool startupObj = argc == 3;
        const auto startupPath = startupObj ? std::optional(std::filesystem::path(argv[2])) : std::nullopt;
        const std::string title = startupObj
            ? "Vulkan OBJ Preview - " + startupPath->filename().string()
            : "Rotating Vulkan Cube";
        VulkanContext renderer(width, height, title.c_str(), std::nullopt, sizeof(painterly::PreviewUniforms));
        // Construct owners after the renderer so buffers are freed before the device.
        std::unordered_map<std::string, GameObject> objects;
        for (const char* name : geometries) {
            objects.try_emplace(name, std::filesystem::path(VULKAN_MODEL_PREVIEW_DIR) /
                (std::string(name) + ".obj"));
        }
        painterly::ParametersController settings;
        settings.geometry = startupObj ? "Startup OBJ" : "Cube";
        auto& initial = objects.try_emplace(settings.geometry, startupPath).first->second;
        initial.load(renderer.getDevice(), renderer.getPhysicalDevice());
        initial.updateParticles(renderer.getDevice(), renderer.getPhysicalDevice(),
            std::vector<painterly::StrokeLayerSettings>(settings.layers.begin(), settings.layers.end()),
            stableSeed(settings.geometry));
        std::cout << "Uploaded " << initial.renderMesh().getVertexCount() << " particle vertices and "
                  << initial.renderMesh().getIndexCount() << " indices.\n";
        Scene scene(static_cast<float>(width) / height, initial);
        std::string geometryError;
        const auto activateGeometry = [&](const char* geometry) {
            try {
                std::string selected(geometry);
                const auto previewTitle = "Vulkan OBJ Preview - " + selected + ".obj";
                auto& object = objects.at(selected);
                object.load(renderer.getDevice(), renderer.getPhysicalDevice());
                renderer.waitIdle();
                object.updateParticles(renderer.getDevice(), renderer.getPhysicalDevice(),
                    std::vector<painterly::StrokeLayerSettings>(settings.layers.begin(), settings.layers.end()),
                    stableSeed(selected));
                scene.activate(object);
                settings.geometry.swap(selected);
                renderer.setWindowTitle(previewTitle.c_str());
                geometryError.clear();
                std::cout << "Displaying " << settings.geometry << ": " << scene.mesh().getVertexCount()
                          << " vertices, " << scene.mesh().getIndexCount() << " indices" << std::endl;
            } catch (const std::exception& error) {
                geometryError = std::string("Could not display ") + geometry + ": " + error.what();
                std::cerr << geometryError << '\n';
            }
        };
        painterly::PreviewUniforms uniforms{};
        renderer.run([&]() {
            if (const char* requested = drawSettings(settings, geometryError, renderer.getDeviceName())) {
                activateGeometry(requested);
            }
            auto& activeObject = objects.at(settings.geometry);
            const std::vector<painterly::StrokeLayerSettings> layerSettings(
                settings.layers.begin(), settings.layers.end());
            if (activeObject.particleSettingsChanged(layerSettings)) {
                renderer.waitIdle();
                activeObject.updateParticles(renderer.getDevice(), renderer.getPhysicalDevice(),
                    layerSettings, stableSeed(settings.geometry));
            }
            const auto model = scene.modelMatrix();
            auto& camera = scene.camera();
            uniforms = painterly::makePreviewUniforms(model, camera.getViewMatrix(),
                camera.getProjectionMatrix(), camera.getPosition(), settings,
                scene.usesParticleMesh(),
                {static_cast<float>(width), static_cast<float>(height)});
            return VulkanContext::Frame{scene.sourceMesh(), scene.mesh(), scene.usesParticleMesh(),
                camera, model, std::as_bytes(std::span{&uniforms, 1})};
        });
    } catch (const std::exception& error) {
        std::cerr << "VulkanPort: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
