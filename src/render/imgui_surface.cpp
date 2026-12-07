#include "render/imgui_surface.h"

#include <imgui.h>
#include <imgui_impl_vulkan.h>

#include "core/log.h"
#include "hud/theme.h"
#include "render/texture_cache.h"
#include "xr/quad_layer.h"
#include "xr/vulkan_context.h"

namespace hud {
namespace {

// Images (map tiles and the like) each panel keeps on the GPU.
constexpr size_t kTextureCapacity = 160;
constexpr int kUploadsPerFrame = 6;

void checkVk(VkResult r) {
  if (r != VK_SUCCESS) HUD_ERROR("imgui vulkan error %d", static_cast<int>(r));
}

ImFont* loadFont(ImGuiIO& io, const std::string& path, float px) {
  ImFont* f = io.Fonts->AddFontFromFileTTF(path.c_str(), px);
  if (!f) {
    HUD_WARN("font %s not found, using built-in font", path.c_str());
    ImFontConfig cfg;
    cfg.SizePixels = px;
    f = io.Fonts->AddFontDefault(&cfg);
  }
  return f;
}

}  // namespace

ImGuiSurface::ImGuiSurface(VulkanContext& vk, QuadLayer& layer, const std::string& fontPath)
    : vk_(vk), layer_(layer) {
  ImGuiContext* previous = ImGui::GetCurrentContext();
  context_ = ImGui::CreateContext();
  ImGui::SetCurrentContext(context_);

  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.DisplaySize = ImVec2(static_cast<float>(layer.extent().width),
                          static_cast<float>(layer.extent().height));
  fonts_.body = loadFont(io, fontPath, theme::kBodySize);
  fonts_.large = loadFont(io, fontPath, theme::kLargeSize);

  ImGui_ImplVulkan_InitInfo init{};
  init.ApiVersion = VK_API_VERSION_1_1;
  init.Instance = vk.instance();
  init.PhysicalDevice = vk.physicalDevice();
  init.Device = vk.device();
  init.QueueFamily = vk.queueFamily();
  init.Queue = vk.queue();
  init.RenderPass = layer.renderPass();
  init.DescriptorPoolSize = kTextureCapacity + 32;  // font + textures + slack
  init.MinImageCount = 2;
  init.ImageCount = std::max(2u, layer.imageCount());
  init.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
  init.CheckVkResultFn = checkVk;
  if (!ImGui_ImplVulkan_Init(&init)) throw std::runtime_error("ImGui_ImplVulkan_Init failed");
  textures_ = std::make_unique<TextureCache>(vk, kTextureCapacity, kUploadsPerFrame);

  ImGui::SetCurrentContext(previous ? previous : context_);
}

ImGuiSurface::~ImGuiSurface() {
  vkDeviceWaitIdle(vk_.device());
  ImGui::SetCurrentContext(context_);
  textures_.reset();  // frees descriptors from this context's pool
  ImGui_ImplVulkan_Shutdown();
  ImGui::DestroyContext(context_);
}

void ImGuiSurface::render(float dt, const std::function<void()>& build) {
  ImGui::SetCurrentContext(context_);
  ImGui::GetIO().DeltaTime = dt > 0 ? dt : 1.0f / 72.0f;
  textures_->beginFrame();

  ImGui_ImplVulkan_NewFrame();
  ImGui::NewFrame();
  build();
  ImGui::Render();

  const uint32_t index = layer_.acquire();
  vk_.submitAndWait([&](VkCommandBuffer cmd) {
    VkClearValue clear{};  // fully transparent
    VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    begin.renderPass = layer_.renderPass();
    begin.framebuffer = layer_.framebuffer(index);
    begin.renderArea.extent = layer_.extent();
    begin.clearValueCount = 1;
    begin.pClearValues = &clear;
    vkCmdBeginRenderPass(cmd, &begin, VK_SUBPASS_CONTENTS_INLINE);
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), cmd);
    vkCmdEndRenderPass(cmd);
  });
  layer_.release();
}

}  // namespace hud
