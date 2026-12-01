#include "application.hpp"

#include <vulkan/vulkan.h>
#include <imgui.h>
#include <fstream>
#include <vector>
#include <iostream>
#include <cstring>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/ext/matrix_clip_space.hpp>
#include <string>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

namespace application {

namespace {

VkShaderModule vk_shader_module_vert;
VkShaderModule vk_shader_module_frag;
VkPipeline vk_pipeline;
VkPipelineLayout vk_pipeline_layout;
VkBuffer vk_vertex_buffer;
VmaAllocation vma_vertex_buffer_allocation;

VkBuffer vk_index_buffer;
VmaAllocation vma_index_buffer_allocation;

uint32_t index_count;

struct Vertex {
	float position[3];
	float color[3];
	float normal[3];
	float uv[2];
};

Vertex makeVertex(float x, float y, float z, float nx, float ny, float nz, float u, float v) {
	Vertex vtx;
	vtx.position[0] = x;
	vtx.position[1] = y;
	vtx.position[2] = z;

	vtx.color[0] = (x + 0.3f) / 0.6f;
	vtx.color[1] = (y + 0.3f) / 0.6f;
	vtx.color[2] = (z + 0.3f) / 0.6f;

	vtx.normal[0] = nx;
	vtx.normal[1] = ny;
	vtx.normal[2] = nz;

	vtx.uv[0] = u;
	vtx.uv[1] = v;
	return vtx;
}

Vertex cube_vertices[] = {
	// ЗАДНЯЯ грань (Z = -0.3) — BACK (хвост)
	// UV: (0.777, 0.333) — (0.988, 0.681)
	makeVertex(-0.3f, -0.3f, -0.3f,  0.0f,  0.0f, -1.0f,  0.777f, 0.681f),
	makeVertex( 0.3f, -0.3f, -0.3f,  0.0f,  0.0f, -1.0f,  0.988f, 0.681f),
	makeVertex( 0.3f,  0.3f, -0.3f,  0.0f,  0.0f, -1.0f,  0.988f, 0.333f),
	makeVertex(-0.3f,  0.3f, -0.3f,  0.0f,  0.0f, -1.0f,  0.777f, 0.333f),

	// ПЕРЕДНЯЯ грань (Z = 0.3) — FRONT (лицо)
	// UV: (0.327, 0.333) — (0.559, 0.681)
	makeVertex(-0.3f, -0.3f,  0.3f,  0.0f,  0.0f,  1.0f,  0.327f, 0.681f),
	makeVertex( 0.3f, -0.3f,  0.3f,  0.0f,  0.0f,  1.0f,  0.559f, 0.681f),
	makeVertex( 0.3f,  0.3f,  0.3f,  0.0f,  0.0f,  1.0f,  0.559f, 0.333f),
	makeVertex(-0.3f,  0.3f,  0.3f,  0.0f,  0.0f,  1.0f,  0.327f, 0.333f),

	// ЛЕВАЯ грань (X = -0.3) — LEFT (бок)
	// UV: (0.012, 0.333) — (0.327, 0.681)
	makeVertex(-0.3f, -0.3f, -0.3f, -1.0f,  0.0f,  0.0f,  0.012f, 0.681f),
	makeVertex(-0.3f,  0.3f, -0.3f, -1.0f,  0.0f,  0.0f,  0.012f, 0.333f),
	makeVertex(-0.3f,  0.3f,  0.3f, -1.0f,  0.0f,  0.0f,  0.327f, 0.333f),
	makeVertex(-0.3f, -0.3f,  0.3f, -1.0f,  0.0f,  0.0f,  0.327f, 0.681f),

	// ПРАВАЯ грань (X = 0.3) — RIGHT (бок)
	// UV: (0.559, 0.333) — (0.777, 0.681)
	makeVertex( 0.3f, -0.3f, -0.3f,  1.0f,  0.0f,  0.0f,  0.777f, 0.681f),
	makeVertex( 0.3f, -0.3f,  0.3f,  1.0f,  0.0f,  0.0f,  0.559f, 0.681f),
	makeVertex( 0.3f,  0.3f,  0.3f,  1.0f,  0.0f,  0.0f,  0.559f, 0.333f),
	makeVertex( 0.3f,  0.3f, -0.3f,  1.0f,  0.0f,  0.0f,  0.777f, 0.333f),

	// НИЖНЯЯ грань (Y = -0.3) — BOTTOM (грудка)
	// UV: (0.327, 0.681) — (0.559, 0.971)
	makeVertex(-0.3f, -0.3f, -0.3f,  0.0f, -1.0f,  0.0f,  0.327f, 0.971f),
	makeVertex( 0.3f, -0.3f, -0.3f,  0.0f, -1.0f,  0.0f,  0.559f, 0.971f),
	makeVertex( 0.3f, -0.3f,  0.3f,  0.0f, -1.0f,  0.0f,  0.559f, 0.681f),
	makeVertex(-0.3f, -0.3f,  0.3f,  0.0f, -1.0f,  0.0f,  0.327f, 0.681f),

	// ВЕРХНЯЯ грань (Y = 0.3) — TOP (уши)
	// UV: (0.327, 0.024) — (0.559, 0.333)
	makeVertex(0.3f,  0.3f, -0.3f,  0.0f,  1.0f,  0.0f,  0.559f, 0.024f),  // ← правый-верх
	makeVertex(-0.3f,  0.3f,  -0.3f,  0.0f,  1.0f,  0.0f,  0.327f, 0.024f),  // ← левый-верх
	makeVertex( -0.3f,  0.3f,  0.3f,  0.0f,  1.0f,  0.0f,  0.327f, 0.333f),  // ← левый-низ
	makeVertex( 0.3f,  0.3f, 0.3f,  0.0f,  1.0f,  0.0f,  0.559f, 0.333f),  // ← правый-низ
};

const uint32_t cube_indices[] = {
	// Задняя грань (смотрим сзади, Z = -0.3)
	0, 3, 2,  0, 2, 1,
	
	// Передняя грань (смотрим спереди, Z = 0.3)
	4, 5, 6,  4, 6, 7,
	
	// Левая грань (смотрим слева, X = -0.3)
	8, 11, 10,  8, 10, 9,
	
	// Правая грань (смотрим справа, X = 0.3)
	12, 13, 14,  12, 14, 15,
	
	// Нижняя грань (смотрим снизу, Y = -0.3)
	16, 17, 18,  16, 18, 19,
	
	// Верхняя грань (смотрим сверху, Y = 0.3)
	20, 23, 22,  20, 22, 21
};

struct SceneUBO {
	glm::mat4 view;
	glm::mat4 proj;
	glm::vec4 cameraPos;     // xyz = позиция камеры, w = padding
	glm::vec4 lightDir;      // xyz = направление света, w = padding
	glm::vec4 lightColor;    // xyz = цвет, w = интенсивность
	glm::vec4 ambientColor;  // xyz = фоновый свет, w = padding
	glm::mat4 lightViewProj; // НОВОЕ: матрица света для теней
};

struct ModelUBO {
	glm::mat4 model;
	glm::vec4 albedo;        // xyz = базовый цвет, w = shininess
	glm::vec4 specularColor; // xyz = цвет блика, w = padding
};

struct PointLight {
	glm::vec4 position;  // xyz = позиция, w = padding
	glm::vec4 color;     // xyz = цвет, w = интенсивность
};

//массив точечных источников 
const int MAX_POINT_LIGHTS = 10;
std::vector<PointLight> point_lights = {
	{ glm::vec4(2.0f, 2.0f, 2.0f, 1.0f), glm::vec4(1.0f, 0.0f, 0.0f, 5.0f) }, 
	{ glm::vec4(-2.0f, -2.0f, 2.0f, 1.0f), glm::vec4(0.0f, 1.0f, 0.0f, 5.0f) } 
};

struct SpotLight {
	glm::vec4 position;    // xyz = позиция, w = padding
	glm::vec4 direction;   // xyz = направление, w = padding
	glm::vec4 color;       // xyz = цвет, w = интенсивность
	glm::vec4 params;      // x = cos(inner), y = cos(outer)
	float inner_angle;   // в градусах
	float outer_angle;   // в градусах
	float padding[2];    // для выравнивания
};

struct SpotLightGPU {
	glm::vec4 position;
	glm::vec4 direction;
	glm::vec4 color;
	glm::vec4 params;
};

struct PushConstants {
	float time;
	uint32_t useTricky;
	uint32_t pointLightCount;
	uint32_t spotLightCount;
	uint32_t showShadowMask;
	uint32_t shadowTestMode;
};
static_assert(sizeof(PushConstants) == 24);

const int MAX_SPOT_LIGHTS = 10;
std::vector<SpotLight> spot_lights = {
	{
		glm::vec4(0.0f, 5.0f, 0.0f, 1.0f),    //сверху
		glm::vec4(0.0f, -1.0f, 0.0f, 0.0f),   //вниз
		glm::vec4(1.0f, 1.0f, 1.0f, 10.0f),   //сolor + intensity
		glm::vec4(0.0f),
		15.0f,   // inner угол
		25.0f,   // outer угол
		{ 0.0f, 0.0f }
	}
};

//storage Buffer для прожекторов
VkBuffer vk_spot_lights_buffer;
VmaAllocation vma_spot_lights_buffer_allocation;
VmaAllocationInfo vma_spot_lights_buffer_info;

//буферы для сцены и модели
VkBuffer vk_scene_uniform_buffer;
VmaAllocation vma_scene_uniform_buffer_allocation;
VmaAllocationInfo vma_scene_uniform_buffer_info;

VkBuffer vk_model_uniform_buffer;
VmaAllocation vma_model_uniform_buffer_allocation;
VmaAllocationInfo vma_model_uniform_buffer_info;

VkBuffer vk_floor_uniform_buffer;
VmaAllocation vma_floor_uniform_buffer_allocation;
VmaAllocationInfo vma_floor_uniform_buffer_info;
VkDescriptorSet vk_floor_descriptor_set;

//дескрипторы (Layout, Pool, Sets)
VkDescriptorSetLayout vk_scene_descriptor_set_layout;
VkDescriptorSetLayout vk_model_descriptor_set_layout;
VkDescriptorPool vk_descriptor_pool;
VkDescriptorSet vk_scene_descriptor_set;
VkDescriptorSet vk_model_descriptor_set;

//Storage Buffer для точечных источников
VkBuffer vk_point_lights_buffer;
VmaAllocation vma_point_lights_buffer_allocation;
VmaAllocationInfo vma_point_lights_buffer_info;

bool use_orthographic = false;

float cube_position[3] = { 0.0f, -0.2f, 0.0f };
float cube_rotation[3] = { 0.0f, 0.0f, 0.0f }; //поворот в градусах
float cube_scale[3]    = { 1.0f, 1.0f, 1.0f }; //масштаб

bool is_animating = false; //анимация
float animation_speed = 1.0f;
float animation_radius = 1.5f; 
float animation_time = 0.0f; //общее время
double last_time = 0.0; //ласт время 
float cube_color[4] = { 1.0f, 1.0f, 1.0f, 1.0f };  // белый

float camera_pos[3] = { -4.0f, 3.0f, 6.0f }; 
float camera_fov = 30.0f;

// Direction of ray travel: negative Y makes the sun shine down onto the floor.
float light_dir[3] = { 1.0f, -1.0f, 1.0f };
float light_color[3] = { 1.0f, 1.0f, 1.0f };
float light_intensity = 1.0f;
float ambient_color[3] = { 0.1f, 0.1f, 0.1f };

float material_specular[3] = { 1.0f, 1.0f, 1.0f };
float material_shininess = 32.0f;

//cтруктура для одной текстуры
struct Texture {
	VkImage image;
	VmaAllocation allocation;
	VkImageView image_view;
	VkDescriptorSet descriptor_set;
	std::string name;   // имя для ImGui
};

//общие для всех текстур 
VkSampler vk_texture_sampler;
VkDescriptorSetLayout vk_texture_descriptor_set_layout;
VkCommandPool vk_texture_command_pool;

constexpr uint32_t SHADOW_MAP_SIZE = 2048;

VkImage vk_shadow_map_image;
VmaAllocation vma_shadow_map_allocation;
VkImageView vk_shadow_map_image_view;
VkSampler vk_shadow_sampler;

VkShaderModule vk_shadow_shader_module_vert;
VkPipeline vk_shadow_pipeline;
VkPipelineLayout vk_shadow_pipeline_layout;

VkDescriptorSetLayout vk_shadow_descriptor_set_layout;
VkDescriptorSet vk_shadow_descriptor_set;

//параметры для UI
float shadow_ortho_size = 5.0f;
float shadow_depth_bias_constant = 1.25f;
float shadow_depth_bias_slope = 1.75f;
float shadow_near_plane = 1.0f;
float shadow_far_plane = 50.0f;
bool show_shadow_mask = false;
bool shadow_test_mode = true;

glm::mat4 light_view_proj;
glm::mat4 g_cube_model;
glm::mat4 g_floor_model;

std::vector<Texture> textures;

int current_texture_index = 0;
float effect_time = 0.0f;
bool use_tricky_sampling = false;
} // namespace

std::vector<char> readFile(const std::string& filename) {
	std::ifstream file(filename, std::ios::ate | std::ios::binary);

	if (!file.is_open()) {
		std::cerr << "Failed to open file: " << filename << '\n';
		return {};
	}

	const size_t file_size = size_t(file.tellg());
	std::vector<char> buffer(file_size);

	file.seekg(0);
	file.read(buffer.data(), std::streamsize(file_size));

	file.close();

	return buffer;
}

VkShaderModule createShaderModule(const std::vector<char>& code) {
	const VkShaderModuleCreateInfo create_info = {
		.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
		.codeSize = code.size(),
		.pCode = reinterpret_cast<const uint32_t*>(code.data()),
	};

	VkShaderModule shader_module;
	if (vkCreateShaderModule(graphics::internal::context.device, &create_info, nullptr, &shader_module) != VK_SUCCESS) {
		std::cerr << "Failed to create shader module\n";
		return VK_NULL_HANDLE;
	}

	return shader_module;
}

bool createGraphicsPipeline() {
	
	const VkPipelineShaderStageCreateInfo shader_stages[] = {
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
			.stage = VK_SHADER_STAGE_VERTEX_BIT,
			.module = vk_shader_module_vert,
			.pName = "main",  // имя функции в шейдере
		},
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
			.stage = VK_SHADER_STAGE_FRAGMENT_BIT,
			.module = vk_shader_module_frag,
			.pName = "main",
		},
	};

	const VkVertexInputBindingDescription vertex_binding = {
		.binding = 0,
		.stride = sizeof(Vertex), 
		.inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
	};

		const VkVertexInputAttributeDescription vertex_attributes[] = {
		{ 
			.location = 0, 
			.binding = 0, 
			.format = VK_FORMAT_R32G32B32_SFLOAT, 
			.offset = offsetof(Vertex, position) 
		},
		{ 
			.location = 1, 
			.binding = 0, 
			.format = VK_FORMAT_R32G32B32_SFLOAT, 
			.offset = offsetof(Vertex, color) 
		},
		{ 
			.location = 2, 
			.binding = 0, 
			.format = VK_FORMAT_R32G32B32_SFLOAT, 
			.offset = offsetof(Vertex, normal) 
		}, 
		{ 
			.location = 3, 
			.binding = 0, 
			.format = VK_FORMAT_R32G32_SFLOAT,    
			.offset = offsetof(Vertex, uv) 
		},
	};

	const VkPipelineVertexInputStateCreateInfo vertex_input = {
		.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
		.vertexBindingDescriptionCount = 1,
		.pVertexBindingDescriptions = &vertex_binding,
		.vertexAttributeDescriptionCount = 4,
		.pVertexAttributeDescriptions = vertex_attributes,
	};

	const VkPipelineInputAssemblyStateCreateInfo input_assembly = {
		.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
		.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,  // треугольники
		.primitiveRestartEnable = VK_FALSE,
	};

	VkViewport viewport = {
		.x = 0.0f,
		.y = 0.0f,
		.width = float(graphics::internal::context.swapchain_extent.width),
		.height = float(graphics::internal::context.swapchain_extent.height),
		.minDepth = 0.0f,
		.maxDepth = 1.0f,
	};

	VkRect2D scissor = {
		.offset = { 0, 0 },
		.extent = graphics::internal::context.swapchain_extent,
	};

	const VkPipelineViewportStateCreateInfo viewport_state = {
		.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
		.viewportCount = 1,
		.pViewports = &viewport,
		.scissorCount = 1,
		.pScissors = &scissor,
	};

	const VkPipelineRasterizationStateCreateInfo rasterization = {
		.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
		.depthClampEnable = VK_FALSE,           // не отсекать по глубине
		.rasterizerDiscardEnable = VK_FALSE,    // не отбрасывать всё
		.polygonMode = VK_POLYGON_MODE_FILL,    // заливать треугольники
		.cullMode = VK_CULL_MODE_NONE,    // отбрасывать задние грани
		.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,  // передние грани — против часовой
		.depthBiasEnable = VK_FALSE,
		.lineWidth = 1.0f,
	};

	const VkPipelineMultisampleStateCreateInfo multisampling = {
		.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
		.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
		.sampleShadingEnable = VK_FALSE,
	};

	const VkPipelineDepthStencilStateCreateInfo depth_stencil = {
		.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
		.depthTestEnable = VK_TRUE,             // включить тест глубины
		.depthWriteEnable = VK_TRUE,            // записывать глубину
		.depthCompareOp = VK_COMPARE_OP_LESS,   // рисовать, если ближе
		.depthBoundsTestEnable = VK_FALSE,
		.stencilTestEnable = VK_FALSE,
	};

	const VkPipelineColorBlendAttachmentState color_blend_attachment = {
		.blendEnable = VK_FALSE,                // без смешивания
		.colorWriteMask = VK_COLOR_COMPONENT_R_BIT |
		                  VK_COLOR_COMPONENT_G_BIT |
		                  VK_COLOR_COMPONENT_B_BIT |
		                  VK_COLOR_COMPONENT_A_BIT,
	};

	const VkPipelineColorBlendStateCreateInfo color_blending = {
		.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
		.logicOpEnable = VK_FALSE,
		.attachmentCount = 1,
		.pAttachments = &color_blend_attachment,
	};

	const VkDescriptorSetLayout set_layouts[] = {
		vk_scene_descriptor_set_layout,
		vk_model_descriptor_set_layout,
		vk_texture_descriptor_set_layout,
		vk_shadow_descriptor_set_layout,   
	};

		const VkPushConstantRange push_range = {
		.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
		.offset = 0,
		.size = sizeof(PushConstants),
	};

	const VkPipelineLayoutCreateInfo pipeline_layout_info = {
		.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
		.setLayoutCount = 4, .pSetLayouts = set_layouts,   
		.pushConstantRangeCount = 1, .pPushConstantRanges = &push_range,
	};

	if (vkCreatePipelineLayout(graphics::internal::context.device, &pipeline_layout_info, nullptr, &vk_pipeline_layout) != VK_SUCCESS) {
		std::cerr << "Failed to create pipeline layout\n";
		return false;
	}

	const VkGraphicsPipelineCreateInfo pipeline_info = {
		.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
		.stageCount = 2,
		.pStages = shader_stages,
		.pVertexInputState = &vertex_input,
		.pInputAssemblyState = &input_assembly,
		.pViewportState = &viewport_state,
		.pRasterizationState = &rasterization,
		.pMultisampleState = &multisampling,
		.pDepthStencilState = &depth_stencil,
		.pColorBlendState = &color_blending,
		.layout = vk_pipeline_layout,
		.renderPass = graphics::internal::context.render_pass,
		.subpass = 0,
	};

	if (vkCreateGraphicsPipelines(graphics::internal::context.device, VK_NULL_HANDLE, 1, &pipeline_info, nullptr, &vk_pipeline) != VK_SUCCESS) {
		std::cerr << "Failed to create graphics pipeline\n";
		return false;
	}

	std::cout << "Graphics pipeline created successfully\n";
	return true;
}

void copyBuffer(VkBuffer src, VkBuffer dst, VkDeviceSize size) {
	//создаём временный command buffer
	VkCommandBufferAllocateInfo alloc_info = {};
	alloc_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	alloc_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	alloc_info.commandPool = vk_texture_command_pool;
	alloc_info.commandBufferCount = 1;

	VkCommandBuffer command_buffer;
	vkAllocateCommandBuffers(graphics::internal::context.device, &alloc_info, &command_buffer);

	VkCommandBufferBeginInfo begin_info = {};
	begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	vkBeginCommandBuffer(command_buffer, &begin_info);

	VkBufferCopy copy_region = {};
	copy_region.size = size;
	vkCmdCopyBuffer(command_buffer, src, dst, 1, &copy_region);

	const VkBufferMemoryBarrier ready = {
		.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,
		.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
		.dstAccessMask = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_INDEX_READ_BIT,
		.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
		.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
		.buffer = dst,
		.offset = 0,
		.size = size,
	};
	vkCmdPipelineBarrier(command_buffer,
		VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,
		0, 0, nullptr, 1, &ready, 0, nullptr);

	vkEndCommandBuffer(command_buffer);

	VkSubmitInfo submit_info = {};
	submit_info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submit_info.commandBufferCount = 1;
	submit_info.pCommandBuffers = &command_buffer;

	vkQueueSubmit(graphics::internal::context.graphics_queue, 1, &submit_info, VK_NULL_HANDLE);
	vkQueueWaitIdle(graphics::internal::context.graphics_queue);

	vkFreeCommandBuffers(graphics::internal::context.device, vk_texture_command_pool, 1, &command_buffer);
}

bool createVertexBuffer() {
	const VkDeviceSize buffer_size = sizeof(cube_vertices);

	//создаём staging buffer 
	VkBuffer staging_buffer;
	VmaAllocation staging_buffer_allocation;
	VmaAllocationInfo staging_buffer_info;

	const VkBufferCreateInfo staging_buffer_info_create = {
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.size = buffer_size,
		.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};

	const VmaAllocationCreateInfo staging_alloc_info = {
		.usage = VMA_MEMORY_USAGE_AUTO,
		.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
	};

	if (vmaCreateBuffer(graphics::internal::context.allocator, &staging_buffer_info_create, &staging_alloc_info,
	                    &staging_buffer, &staging_buffer_allocation, &staging_buffer_info) != VK_SUCCESS) {
		std::cerr << "Failed to create staging buffer for vertex buffer\n";
		return false;
	}

	//копируем данные в staging
	memcpy(staging_buffer_info.pMappedData, cube_vertices, buffer_size);
	vmaFlushAllocation(graphics::internal::context.allocator, staging_buffer_allocation, 0, VK_WHOLE_SIZE);

	//создаём vertex buffer в VRAM 
	const VkBufferCreateInfo buffer_info = {
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.size = buffer_size,
		.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};

	const VmaAllocationCreateInfo allocation_info = {
		.usage = VMA_MEMORY_USAGE_AUTO,  
	};

	if (vmaCreateBuffer(graphics::internal::context.allocator, &buffer_info, &allocation_info,
	                    &vk_vertex_buffer, &vma_vertex_buffer_allocation,
	                    nullptr) != VK_SUCCESS) {
		std::cerr << "Failed to create vertex buffer\n";
		vmaDestroyBuffer(graphics::internal::context.allocator, staging_buffer, staging_buffer_allocation);
		return false;
	}

	//копируем staging → vertex buffer (через GPU)
	copyBuffer(staging_buffer, vk_vertex_buffer, buffer_size);

	//уничтожаем staging
	vmaDestroyBuffer(graphics::internal::context.allocator, staging_buffer, staging_buffer_allocation);

	std::cout << "Vertex buffer (VRAM) created successfully\n";
	return true;
}

bool createIndexBuffer() {
	index_count = sizeof(cube_indices) / sizeof(cube_indices[0]);
	const VkDeviceSize buffer_size = sizeof(cube_indices);

	VkBuffer staging_buffer;
	VmaAllocation staging_buffer_allocation;
	VmaAllocationInfo staging_buffer_info;

	const VkBufferCreateInfo staging_buffer_info_create = {
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.size = buffer_size,
		.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};

	const VmaAllocationCreateInfo staging_alloc_info = {
		.usage = VMA_MEMORY_USAGE_AUTO,
		.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
	};

	if (vmaCreateBuffer(graphics::internal::context.allocator, &staging_buffer_info_create, &staging_alloc_info,
	                    &staging_buffer, &staging_buffer_allocation, &staging_buffer_info) != VK_SUCCESS) {
		std::cerr << "Failed to create staging buffer for index buffer\n";
		return false;
	}

	memcpy(staging_buffer_info.pMappedData, cube_indices, buffer_size);
	vmaFlushAllocation(graphics::internal::context.allocator, staging_buffer_allocation, 0, VK_WHOLE_SIZE);

	const VkBufferCreateInfo buffer_info = {
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.size = buffer_size,
		.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};

	const VmaAllocationCreateInfo allocation_info = {
		.usage = VMA_MEMORY_USAGE_AUTO,
	};

	if (vmaCreateBuffer(graphics::internal::context.allocator, &buffer_info, &allocation_info,
	                    &vk_index_buffer, &vma_index_buffer_allocation,
	                    nullptr) != VK_SUCCESS) {
		std::cerr << "Failed to create index buffer\n";
		vmaDestroyBuffer(graphics::internal::context.allocator, staging_buffer, staging_buffer_allocation);
		return false;
	}

	copyBuffer(staging_buffer, vk_index_buffer, buffer_size);

	vmaDestroyBuffer(graphics::internal::context.allocator, staging_buffer, staging_buffer_allocation);

	std::cout << "Index buffer (VRAM) created successfully\n";
	return true;
}

bool createSceneUniformBuffer() {
	const VkDeviceSize buffer_size = sizeof(SceneUBO);
	const VkBufferCreateInfo buffer_info = {
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = buffer_size,
		.usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};
	const VmaAllocationCreateInfo allocation_info = {
		.usage = VMA_MEMORY_USAGE_AUTO,
		.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
	};
	if (vmaCreateBuffer(graphics::internal::context.allocator, &buffer_info, &allocation_info,
	                    &vk_scene_uniform_buffer, &vma_scene_uniform_buffer_allocation,
	                    &vma_scene_uniform_buffer_info) != VK_SUCCESS) {
		std::cerr << "Failed to create scene uniform buffer\n";
		return false;
	}
	std::cout << "Scene UBO created successfully\n";
	return true;
}

bool createModelUniformBuffer() {
	const VkDeviceSize buffer_size = sizeof(ModelUBO);
	const VkBufferCreateInfo buffer_info = {
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = buffer_size,
		.usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};
	const VmaAllocationCreateInfo allocation_info = {
		.usage = VMA_MEMORY_USAGE_AUTO,
		.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
	};
	if (vmaCreateBuffer(graphics::internal::context.allocator, &buffer_info, &allocation_info,
	                    &vk_model_uniform_buffer, &vma_model_uniform_buffer_allocation,
	                    &vma_model_uniform_buffer_info) != VK_SUCCESS) {
		std::cerr << "Failed to create model uniform buffer\n";
		return false;
	}
	std::cout << "Model UBO created successfully\n";
	return true;
}

bool createFloorUniformBuffer() {
	const VkDeviceSize buffer_size = sizeof(ModelUBO);
	const VkBufferCreateInfo buffer_info = {
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = buffer_size,
		.usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};
	const VmaAllocationCreateInfo allocation_info = {
		.usage = VMA_MEMORY_USAGE_AUTO,
		.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
	};
	if (vmaCreateBuffer(graphics::internal::context.allocator, &buffer_info, &allocation_info,
	                    &vk_floor_uniform_buffer, &vma_floor_uniform_buffer_allocation,
	                    &vma_floor_uniform_buffer_info) != VK_SUCCESS) {
		std::cerr << "Failed to create floor uniform buffer\n";
		return false;
	}
	std::cout << "Floor UBO created successfully\n";
	return true;
}

bool createPointLightsBuffer() {
	//резервируем память под максимальное количество источников
	const VkDeviceSize buffer_size = sizeof(PointLight) * MAX_POINT_LIGHTS;

	const VkBufferCreateInfo buffer_info = {
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.size = buffer_size,
		.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,  
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};

	const VmaAllocationCreateInfo allocation_info = {
		.usage = VMA_MEMORY_USAGE_AUTO,
		.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
		         VMA_ALLOCATION_CREATE_MAPPED_BIT,
	};

	if (vmaCreateBuffer(graphics::internal::context.allocator, &buffer_info, &allocation_info,
	                    &vk_point_lights_buffer, &vma_point_lights_buffer_allocation,
	                    &vma_point_lights_buffer_info) != VK_SUCCESS) {
		std::cerr << "Failed to create point lights storage buffer\n";
		return false;
	}

	std::cout << "Point Lights Storage Buffer created successfully\n";
	return true;
}

bool createSpotLightsBuffer() {
	const VkDeviceSize buffer_size = sizeof(SpotLightGPU) * MAX_SPOT_LIGHTS;

	const VkBufferCreateInfo buffer_info = {
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.size = buffer_size,
		.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};

	const VmaAllocationCreateInfo allocation_info = {
		.usage = VMA_MEMORY_USAGE_AUTO,
		.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
		         VMA_ALLOCATION_CREATE_MAPPED_BIT,
	};

	if (vmaCreateBuffer(graphics::internal::context.allocator, &buffer_info, &allocation_info,
	                    &vk_spot_lights_buffer, &vma_spot_lights_buffer_allocation,
	                    &vma_spot_lights_buffer_info) != VK_SUCCESS) {
		std::cerr << "Failed to create spot lights storage buffer\n";
		return false;
	}

	std::cout << "Spot Lights Storage Buffer created successfully\n";
	return true;
}

void copyBufferToImage(VkBuffer buffer, VkImage image, uint32_t width, uint32_t height) {
	//создаём временный command buffer
	VkCommandBufferAllocateInfo alloc_info = {};
	alloc_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	alloc_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	alloc_info.commandPool = vk_texture_command_pool; // Используем твой основной пул
	alloc_info.commandBufferCount = 1;

	VkCommandBuffer command_buffer;
	vkAllocateCommandBuffers(graphics::internal::context.device, &alloc_info, &command_buffer);

	VkCommandBufferBeginInfo begin_info = {};
	begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	vkBeginCommandBuffer(command_buffer, &begin_info);

	//переводим изображение в layout TRANSFER_DST_OPTIMAL
	VkImageMemoryBarrier barrier = {};
	barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
	barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
	barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.image = image;
	barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	barrier.subresourceRange.baseMipLevel = 0;
	barrier.subresourceRange.levelCount = 1;
	barrier.subresourceRange.baseArrayLayer = 0;
	barrier.subresourceRange.layerCount = 1;
	barrier.srcAccessMask = 0;
	barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

	vkCmdPipelineBarrier(command_buffer,
		VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
		0, 0, nullptr, 0, nullptr, 1, &barrier);

	//копируем данные
	VkBufferImageCopy region = {};
	region.bufferOffset = 0;
	region.bufferRowLength = 0;
	region.bufferImageHeight = 0;
	region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	region.imageSubresource.mipLevel = 0;
	region.imageSubresource.baseArrayLayer = 0;
	region.imageSubresource.layerCount = 1;
	region.imageOffset = {0, 0, 0};
	region.imageExtent = {width, height, 1};

	vkCmdCopyBufferToImage(command_buffer, buffer, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

	//переводим изображение в layout SHADER_READ_ONLY_OPTIMAL 
	barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
	barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
	barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

	vkCmdPipelineBarrier(command_buffer,
		VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
		0, 0, nullptr, 0, nullptr, 1, &barrier);

	vkEndCommandBuffer(command_buffer);

	//отправляем команды на GPU
	VkSubmitInfo submit_info = {};
	submit_info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submit_info.commandBufferCount = 1;
	submit_info.pCommandBuffers = &command_buffer;

	vkQueueSubmit(graphics::internal::context.graphics_queue, 1, &submit_info, VK_NULL_HANDLE);
	vkQueueWaitIdle(graphics::internal::context.graphics_queue); 

	vkFreeCommandBuffers(graphics::internal::context.device, vk_texture_command_pool, 1, &command_buffer);
}

bool createTextureFromFile(const char* filename, const std::string& name) {
	int tex_width, tex_height, tex_channels;
	stbi_uc* pixels = stbi_load(filename, &tex_width, &tex_height, &tex_channels, STBI_rgb_alpha);
	if (!pixels) {
		std::cerr << "Failed to load texture: " << filename << '\n';
		return false;
	}

	const VkDeviceSize image_size = VkDeviceSize(tex_width) * VkDeviceSize(tex_height) * 4;

	VkBuffer staging_buffer;
	VmaAllocation staging_buffer_allocation;
	VmaAllocationInfo staging_buffer_info;

	const VkBufferCreateInfo staging_buffer_info_create = {
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.size = image_size,
		.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};

	const VmaAllocationCreateInfo staging_alloc_info = {
		.usage = VMA_MEMORY_USAGE_AUTO,
		.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
	};

	if (vmaCreateBuffer(graphics::internal::context.allocator, &staging_buffer_info_create, &staging_alloc_info,
	                    &staging_buffer, &staging_buffer_allocation, &staging_buffer_info) != VK_SUCCESS) {
		std::cerr << "Failed to create staging buffer for texture\n";
		stbi_image_free(pixels);
		return false;
	}

	memcpy(staging_buffer_info.pMappedData, pixels, image_size);
	vmaFlushAllocation(graphics::internal::context.allocator, staging_buffer_allocation, 0, VK_WHOLE_SIZE);
	stbi_image_free(pixels);

	Texture tex;
	tex.name = name;

	const VkImageCreateInfo image_info = {
		.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
		.imageType = VK_IMAGE_TYPE_2D,
		.format = VK_FORMAT_R8G8B8A8_SRGB,
		.extent = { uint32_t(tex_width), uint32_t(tex_height), 1 },
		.mipLevels = 1,
		.arrayLayers = 1,
		.samples = VK_SAMPLE_COUNT_1_BIT,
		.tiling = VK_IMAGE_TILING_OPTIMAL,
		.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
		.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
	};

	const VmaAllocationCreateInfo image_alloc_info = {
		.usage = VMA_MEMORY_USAGE_AUTO,
	};

	if (vmaCreateImage(graphics::internal::context.allocator, &image_info, &image_alloc_info,
	                   &tex.image, &tex.allocation, nullptr) != VK_SUCCESS) {
		std::cerr << "Failed to create texture image\n";
		vmaDestroyBuffer(graphics::internal::context.allocator, staging_buffer, staging_buffer_allocation);
		return false;
	}

	copyBufferToImage(staging_buffer, tex.image, uint32_t(tex_width), uint32_t(tex_height));

	const VkImageViewCreateInfo view_info = {
		.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
		.image = tex.image,
		.viewType = VK_IMAGE_VIEW_TYPE_2D,
		.format = VK_FORMAT_R8G8B8A8_SRGB,
		.subresourceRange = {
			.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
			.baseMipLevel = 0,
			.levelCount = 1,
			.baseArrayLayer = 0,
			.layerCount = 1,
		},
	};

	if (vkCreateImageView(graphics::internal::context.device, &view_info, nullptr, &tex.image_view) != VK_SUCCESS) {
		std::cerr << "Failed to create texture image view\n";
		vmaDestroyBuffer(graphics::internal::context.allocator, staging_buffer, staging_buffer_allocation);
		return false;
	}

	vmaDestroyBuffer(graphics::internal::context.allocator, staging_buffer, staging_buffer_allocation);

	textures.push_back(tex);

	std::cout << "Texture loaded: " << name << " (" << tex_width << "x" << tex_height << ")\n";
	return true;
}

bool createTextureSampler() {
	const VkSamplerCreateInfo sampler_info = {
		.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
		.magFilter = VK_FILTER_LINEAR,
		.minFilter = VK_FILTER_LINEAR,
		.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
		.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT,
		.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT,
		.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT,
		.anisotropyEnable = VK_FALSE,
		.maxAnisotropy = 1.0f,
		.compareEnable = VK_FALSE,
		.compareOp = VK_COMPARE_OP_ALWAYS,
		.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK,
		.unnormalizedCoordinates = VK_FALSE,
	};

	if (vkCreateSampler(graphics::internal::context.device, &sampler_info, nullptr, &vk_texture_sampler) != VK_SUCCESS) {
		std::cerr << "Failed to create texture sampler\n";
		return false;
	}
	std::cout << "Texture Sampler created successfully\n";
	return true;
}

bool createShadowMap() {
	const VkImageCreateInfo image_info = {
		.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
		.imageType = VK_IMAGE_TYPE_2D,
		.format = VK_FORMAT_D32_SFLOAT, 
		.extent = { SHADOW_MAP_SIZE, SHADOW_MAP_SIZE, 1 },
		.mipLevels = 1,
		.arrayLayers = 1,
		.samples = VK_SAMPLE_COUNT_1_BIT,
		.tiling = VK_IMAGE_TILING_OPTIMAL,
		.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
		.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
	};

	const VmaAllocationCreateInfo alloc_info = {
		.usage = VMA_MEMORY_USAGE_AUTO,
	};

	if (vmaCreateImage(graphics::internal::context.allocator, &image_info, &alloc_info,
	                   &vk_shadow_map_image, &vma_shadow_map_allocation, nullptr) != VK_SUCCESS) {
		std::cerr << "Failed to create shadow map image\n";
		return false;
	}

	const VkImageViewCreateInfo view_info = {
		.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
		.image = vk_shadow_map_image,
		.viewType = VK_IMAGE_VIEW_TYPE_2D,
		.format = VK_FORMAT_D32_SFLOAT,
		.subresourceRange = {
			.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,
			.baseMipLevel = 0, .levelCount = 1,
			.baseArrayLayer = 0, .layerCount = 1,
		},
	};

	if (vkCreateImageView(graphics::internal::context.device, &view_info, nullptr,
	                      &vk_shadow_map_image_view) != VK_SUCCESS) {
		std::cerr << "Failed to create shadow map image view\n";
		return false;
	}

	std::cout << "Shadow map created (" << SHADOW_MAP_SIZE << "x" << SHADOW_MAP_SIZE << ")\n";
	return true;
}

bool createShadowSampler() {
	const VkSamplerCreateInfo sampler_info = {
		.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
		.magFilter = VK_FILTER_LINEAR,     //аппаратный PCF
		.minFilter = VK_FILTER_LINEAR,
		.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
		.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
		.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
		.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
		.anisotropyEnable = VK_FALSE,
		.maxAnisotropy = 1.0f,
		.compareEnable = VK_TRUE,          //включаем режим сравнения
		.compareOp = VK_COMPARE_OP_LESS,  
		.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE, //за пределами - свет
		.unnormalizedCoordinates = VK_FALSE,
	};

	if (vkCreateSampler(graphics::internal::context.device, &sampler_info, nullptr,
	                    &vk_shadow_sampler) != VK_SUCCESS) {
		std::cerr << "Failed to create shadow sampler\n";
		return false;
	}

	std::cout << "Shadow sampler created\n";
	return true;
}

bool createShadowDescriptorSetLayout() {
	const VkDescriptorSetLayoutBinding binding = {
		.binding = 0,
		.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
		.descriptorCount = 1,
		.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
		.pImmutableSamplers = &vk_shadow_sampler,
	};

	const VkDescriptorSetLayoutCreateInfo layout_info = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
		.bindingCount = 1,
		.pBindings = &binding,
	};

	if (vkCreateDescriptorSetLayout(graphics::internal::context.device, &layout_info, nullptr,
	                                &vk_shadow_descriptor_set_layout) != VK_SUCCESS) {
		return false;
	}
	return true;
}

bool createShadowDescriptorSet() {
	const VkDescriptorSetAllocateInfo alloc_info = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
		.descriptorPool = vk_descriptor_pool,
		.descriptorSetCount = 1,
		.pSetLayouts = &vk_shadow_descriptor_set_layout,
	};
	if (vkAllocateDescriptorSets(graphics::internal::context.device, &alloc_info,
	                              &vk_shadow_descriptor_set) != VK_SUCCESS) return false;

	const VkDescriptorImageInfo image_info = {
		.sampler = VK_NULL_HANDLE,
		.imageView = vk_shadow_map_image_view,
		.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
	};

	const VkWriteDescriptorSet write = {
		.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
		.dstSet = vk_shadow_descriptor_set,
		.dstBinding = 0,
		.descriptorCount = 1,
		.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
		.pImageInfo = &image_info,
	};

	vkUpdateDescriptorSets(graphics::internal::context.device, 1, &write, 0, nullptr);
	return true;
}

bool createShadowPipeline() {
    const std::vector<char> shadow_vert_code = readFile("shaders/shadow.vert.spv");
    if (shadow_vert_code.empty()) {
        std::cerr << "Failed to read shaders/shadow.vert.spv\n";
        return false;
    }
    vk_shadow_shader_module_vert = createShaderModule(shadow_vert_code);
    if (vk_shadow_shader_module_vert == VK_NULL_HANDLE) {
        return false;
    }

    const VkPipelineShaderStageCreateInfo stage = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
        .stage = VK_SHADER_STAGE_VERTEX_BIT,
        .module = vk_shadow_shader_module_vert,
        .pName = "main",
    };

    const VkVertexInputBindingDescription vertex_binding = {
        .binding = 0,
        .stride = sizeof(Vertex),
        .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
    };
    const VkVertexInputAttributeDescription vertex_attrs[] = {
        {
            .location = 0,
            .binding = 0,
            .format = VK_FORMAT_R32G32B32_SFLOAT,
            .offset = offsetof(Vertex, position),
        },
    };
    const VkPipelineVertexInputStateCreateInfo vertex_input = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = 1,
        .pVertexBindingDescriptions = &vertex_binding,
        .vertexAttributeDescriptionCount = 1,
        .pVertexAttributeDescriptions = vertex_attrs,
    };

    const VkPipelineInputAssemblyStateCreateInfo input_assembly = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
    };

    VkViewport viewport = {
        .x = 0.0f,
        .y = 0.0f,
        .width = float(SHADOW_MAP_SIZE),
        .height = float(SHADOW_MAP_SIZE),
        .minDepth = 0.0f,
        .maxDepth = 1.0f,
    };
    VkRect2D scissor = {
        .offset = { 0, 0 },
        .extent = { SHADOW_MAP_SIZE, SHADOW_MAP_SIZE },
    };
    const VkPipelineViewportStateCreateInfo viewport_state = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1,
        .pViewports = &viewport,
        .scissorCount = 1,
        .pScissors = &scissor,
    };

    const VkPipelineRasterizationStateCreateInfo rasterization = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .depthClampEnable = VK_FALSE,
        .rasterizerDiscardEnable = VK_FALSE,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = VK_CULL_MODE_NONE,
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
        .depthBiasEnable = VK_TRUE,
        .depthBiasConstantFactor = shadow_depth_bias_constant,
        .depthBiasSlopeFactor = shadow_depth_bias_slope,
        .lineWidth = 1.0f,
    };

    const VkPipelineMultisampleStateCreateInfo multisampling = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
    };

    const VkPipelineDepthStencilStateCreateInfo depth_stencil = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = VK_TRUE,
        .depthWriteEnable = VK_TRUE,
        .depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL,
        .depthBoundsTestEnable = VK_FALSE,
        .stencilTestEnable = VK_FALSE,
    };

    const VkPipelineRenderingCreateInfo rendering_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .colorAttachmentCount = 0,
        .pColorAttachmentFormats = nullptr,
        .depthAttachmentFormat = VK_FORMAT_D32_SFLOAT,
        .stencilAttachmentFormat = VK_FORMAT_UNDEFINED,
    };

    const VkPushConstantRange push_range = {
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
        .offset = 0,
        .size = sizeof(glm::mat4) * 2,
    };

    const VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 0,
        .pSetLayouts = nullptr,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &push_range,
    };
    if (vkCreatePipelineLayout(graphics::internal::context.device, &layout_info, nullptr,
                                &vk_shadow_pipeline_layout) != VK_SUCCESS) {
        std::cerr << "Failed to create shadow pipeline layout\n";
        return false;
    }

    const VkDynamicState dynamic_states[] = {
        VK_DYNAMIC_STATE_DEPTH_BIAS,
    };
    const VkPipelineDynamicStateCreateInfo dynamic_state = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = 1,
        .pDynamicStates = dynamic_states,
    };

    const VkGraphicsPipelineCreateInfo pipeline_info = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = &rendering_info,
        .stageCount = 1,
        .pStages = &stage,
        .pVertexInputState = &vertex_input,
        .pInputAssemblyState = &input_assembly,
        .pViewportState = &viewport_state,
        .pRasterizationState = &rasterization,
        .pMultisampleState = &multisampling,
        .pDepthStencilState = &depth_stencil,
        .pColorBlendState = nullptr,
        .pDynamicState = &dynamic_state,
        .layout = vk_shadow_pipeline_layout,
        .renderPass = VK_NULL_HANDLE,
        .subpass = 0,
    };

    if (vkCreateGraphicsPipelines(graphics::internal::context.device, VK_NULL_HANDLE,
                                   1, &pipeline_info, nullptr, &vk_shadow_pipeline) != VK_SUCCESS) {
        std::cerr << "Failed to create shadow pipeline\n";
        return false;
    }

    std::cout << "Shadow pipeline created successfully\n";
    return true;
}

bool createSceneDescriptorSetLayout() {
	const VkDescriptorSetLayoutBinding bindings[] = {
		{
			.binding = 0,
			.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
			.descriptorCount = 1,
			.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
		},
		{
			.binding = 1,
			.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			.descriptorCount = 1,
			.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
		},
		{
			.binding = 2,                                     
			.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			.descriptorCount = 1,
			.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
		}
	};

	const VkDescriptorSetLayoutCreateInfo layout_info = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
		.bindingCount = 3,                                     
		.pBindings = bindings,
	};

	if (vkCreateDescriptorSetLayout(graphics::internal::context.device, &layout_info, nullptr, &vk_scene_descriptor_set_layout) != VK_SUCCESS) {
		return false;
	}
	std::cout << "Scene Layout created successfully\n";
	return true;
}

bool createModelDescriptorSetLayout() {
	const VkDescriptorSetLayoutBinding binding = {
		.binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 1,
		.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
	};
	const VkDescriptorSetLayoutCreateInfo layout_info = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 1, .pBindings = &binding,
	};
	if (vkCreateDescriptorSetLayout(graphics::internal::context.device, &layout_info, nullptr, &vk_model_descriptor_set_layout) != VK_SUCCESS) {
		return false;
	}
	std::cout << "Model Layout created successfully\n";
	return true;
}

bool createTextureDescriptorSetLayout() {
	const VkDescriptorSetLayoutBinding binding = {
		.binding = 0,
		.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
		.descriptorCount = 1,
		.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
		.pImmutableSamplers = nullptr,
	};

	const VkDescriptorSetLayoutCreateInfo layout_info = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
		.bindingCount = 1,
		.pBindings = &binding,
	};

	if (vkCreateDescriptorSetLayout(graphics::internal::context.device, &layout_info, nullptr, &vk_texture_descriptor_set_layout) != VK_SUCCESS) {
		return false;
	}
	std::cout << "Texture Layout created successfully\n";
	return true;
}

bool createTextureDescriptorSets() {
	for (auto& tex : textures) {
		const VkDescriptorSetAllocateInfo alloc_info = {
			.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
			.descriptorPool = vk_descriptor_pool,
			.descriptorSetCount = 1,
			.pSetLayouts = &vk_texture_descriptor_set_layout,
		};

		if (vkAllocateDescriptorSets(graphics::internal::context.device, &alloc_info, &tex.descriptor_set) != VK_SUCCESS) {
			std::cerr << "Failed to allocate descriptor set for texture: " << tex.name << '\n';
			return false;
		}

		const VkDescriptorImageInfo image_info = {
			.sampler = vk_texture_sampler,
			.imageView = tex.image_view,
			.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
		};

		const VkWriteDescriptorSet descriptor_write = {
			.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
			.dstSet = tex.descriptor_set,
			.dstBinding = 0,
			.dstArrayElement = 0,
			.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
			.descriptorCount = 1,
			.pImageInfo = &image_info,
		};

		vkUpdateDescriptorSets(graphics::internal::context.device, 1, &descriptor_write, 0, nullptr);
	}

	std::cout << "Texture Descriptor Sets created: " << textures.size() << "\n";
	return true;
}

bool createDescriptorPool() {
	const uint32_t texture_count = uint32_t(textures.size());

	const VkDescriptorPoolSize pool_sizes[] = {
		{ .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 3 },   
		{ .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 2 },
		{ .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = texture_count + 1 },
	};

	const VkDescriptorPoolCreateInfo pool_info = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
		.poolSizeCount = 3,
		.pPoolSizes = pool_sizes,
		.maxSets = 4 + texture_count,  //2 (Scene, Model) + 1 (Shadow) + текстуры
	};

	if (vkCreateDescriptorPool(graphics::internal::context.device, &pool_info, nullptr, &vk_descriptor_pool) != VK_SUCCESS) {
		return false;
	}
	return true;
}

bool createDescriptorSets() {
	//сцена
	const VkDescriptorSetAllocateInfo scene_alloc = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = vk_descriptor_pool,
		.descriptorSetCount = 1, .pSetLayouts = &vk_scene_descriptor_set_layout,
	};
	if (vkAllocateDescriptorSets(graphics::internal::context.device, &scene_alloc, &vk_scene_descriptor_set) != VK_SUCCESS) return false;

	const VkDescriptorBufferInfo scene_buf = { .buffer = vk_scene_uniform_buffer, .offset = 0, .range = sizeof(SceneUBO) };
	const VkDescriptorBufferInfo point_lights_buf = { .buffer = vk_point_lights_buffer, .offset = 0, .range = VK_WHOLE_SIZE };
	const VkDescriptorBufferInfo spot_lights_buf = { .buffer = vk_spot_lights_buffer, .offset = 0, .range = VK_WHOLE_SIZE };

	const VkWriteDescriptorSet scene_writes[] = {
		{
			.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = vk_scene_descriptor_set,
			.dstBinding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 1, .pBufferInfo = &scene_buf,
		},
		{
			.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = vk_scene_descriptor_set,
			.dstBinding = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 1, .pBufferInfo = &point_lights_buf,
		},
		{
			.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = vk_scene_descriptor_set,
			.dstBinding = 2, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 1, .pBufferInfo = &spot_lights_buf,
		}
	};

	vkUpdateDescriptorSets(graphics::internal::context.device, 3, scene_writes, 0, nullptr);

	//модель
	const VkDescriptorSetAllocateInfo model_alloc = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = vk_descriptor_pool,
		.descriptorSetCount = 1, .pSetLayouts = &vk_model_descriptor_set_layout,
	};
	if (vkAllocateDescriptorSets(graphics::internal::context.device, &model_alloc, &vk_model_descriptor_set) != VK_SUCCESS) return false;

	const VkDescriptorBufferInfo model_buf = { .buffer = vk_model_uniform_buffer, .offset = 0, .range = sizeof(ModelUBO) };
	const VkWriteDescriptorSet model_write = {
		.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = vk_model_descriptor_set,
		.dstBinding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 1, .pBufferInfo = &model_buf,
	};
	vkUpdateDescriptorSets(graphics::internal::context.device, 1, &model_write, 0, nullptr);

	//пол
	const VkDescriptorSetAllocateInfo floor_alloc = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = vk_descriptor_pool,
		.descriptorSetCount = 1, .pSetLayouts = &vk_model_descriptor_set_layout,
	};
	if (vkAllocateDescriptorSets(graphics::internal::context.device, &floor_alloc, &vk_floor_descriptor_set) != VK_SUCCESS) return false;

	const VkDescriptorBufferInfo floor_buf = { .buffer = vk_floor_uniform_buffer, .offset = 0, .range = sizeof(ModelUBO) };
	const VkWriteDescriptorSet floor_write = {
		.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = vk_floor_descriptor_set,
		.dstBinding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 1, .pBufferInfo = &floor_buf,
	};
	vkUpdateDescriptorSets(graphics::internal::context.device, 1, &floor_write, 0, nullptr);

	std::cout << "Descriptor Sets created successfully\n";
	return true;
}



bool initialize() {
	const std::vector<char> vert_code = readFile("shaders/cube.vert.spv");
	if (vert_code.empty()) {
		std::cerr << "Failed to read vertex shader\n";
		return false;
	}

	const std::vector<char> frag_code = readFile("shaders/cube.frag.spv");
	if (frag_code.empty()) {
		std::cerr << "Failed to read fragment shader\n";
		return false;
	}

	vk_shader_module_vert = createShaderModule(vert_code);
	if (vk_shader_module_vert == VK_NULL_HANDLE) {
		std::cerr << "Failed to create vertex shader module\n";
		return false;
	}

	vk_shader_module_frag = createShaderModule(frag_code);
	if (vk_shader_module_frag == VK_NULL_HANDLE) {
		std::cerr << "Failed to create fragment shader module\n";
		return false;
	}

	if (!createSceneDescriptorSetLayout()) return false;
	if (!createModelDescriptorSetLayout()) return false;

	if (!createTextureDescriptorSetLayout()) {
			std::cerr << "Failed to create texture descriptor set layout\n";
			return false;
	}

	if (!createShadowMap()) {
		std::cerr << "Failed to create shadow map\n";
		return false;
	}
	if (!createShadowSampler()) {
		std::cerr << "Failed to create shadow sampler\n";
		return false;
	}
	if (!createShadowDescriptorSetLayout()) {
		std::cerr << "Failed to create shadow descriptor set layout\n";
		return false;
	}

	if (!createGraphicsPipeline()) {
		std::cerr << "Failed to create graphics pipeline\n";
		return false;
	}
	if (!createShadowPipeline()) {
		std::cerr << "Failed to create shadow pipeline\n";
		return false;
	}

	vkDestroyShaderModule(graphics::internal::context.device, vk_shader_module_vert, nullptr);
	vkDestroyShaderModule(graphics::internal::context.device, vk_shader_module_frag, nullptr);
	vk_shader_module_vert = VK_NULL_HANDLE;
	vk_shader_module_frag = VK_NULL_HANDLE;

	//создаём command pool для текстуры
	const VkCommandPoolCreateInfo pool_info = {
		.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
		.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
		.queueFamilyIndex = graphics::internal::context.graphics_queue_index,
	};

	if (vkCreateCommandPool(graphics::internal::context.device, &pool_info, nullptr, &vk_texture_command_pool) != VK_SUCCESS) {
		std::cerr << "Failed to create texture command pool\n";
		return false;
	}

	if (!createVertexBuffer()) {
		std::cerr << "Failed to create vertex buffer\n";
		return false;
	}

	if (!createIndexBuffer()) {
		std::cerr << "Failed to create index buffer\n";
		return false;
	}

	if (!createSceneUniformBuffer()) return false;
	if (!createModelUniformBuffer()) return false;
	if (!createFloorUniformBuffer()) return false;
	if (!createPointLightsBuffer()) return false;
	if (!createSpotLightsBuffer()) return false;

	if (!createTextureSampler()) {
		std::cerr << "Failed to create texture sampler\n";
		return false;
	}

	if (!createTextureFromFile("textures/dog.png", "Dog")) {
		std::cerr << "Failed to load dog texture\n";
		return false;
	}
	if (!createTextureFromFile("textures/texture.jpeg", "Texture")) {
		std::cerr << "Failed to load texture\n";
		return false;
	}
	if (!createTextureFromFile("textures/water.jpg", "Water")) {
		std::cerr << "Failed to load water texture\n";
		return false;
	}

	if (!createDescriptorPool()) {
		std::cerr << "Failed to create descriptor pool\n";
		return false;
	}
	if (!createDescriptorSets()) {
		std::cerr << "Failed to create descriptor sets\n";
		return false;
	}
	
	// Создаем shadow descriptor set ПОСЛЕ создания пула!
	if (!createShadowDescriptorSet()) {
		std::cerr << "Failed to create shadow descriptor set\n";
		return false;
	}

	if (!createTextureDescriptorSets()) {
		std::cerr << "Failed to create texture descriptor sets\n";
		return false;
	}

	std::cout << "Application initialized successfully\n";
	return true;
}

void shutdown() {
	auto& context = graphics::internal::context;
	vkQueueWaitIdle(context.graphics_queue);

	if (vk_shader_module_vert != VK_NULL_HANDLE) {
		vkDestroyShaderModule(context.device, vk_shader_module_vert, nullptr);
	}
	if (vk_shader_module_frag != VK_NULL_HANDLE) {
		vkDestroyShaderModule(context.device, vk_shader_module_frag, nullptr);
	}

	vkDestroyPipeline(context.device, vk_pipeline, nullptr);
	vkDestroyPipelineLayout(context.device, vk_pipeline_layout, nullptr);

	vkDestroyPipeline(context.device, vk_shadow_pipeline, nullptr);
	vkDestroyPipelineLayout(context.device, vk_shadow_pipeline_layout, nullptr);
	vkDestroyShaderModule(context.device, vk_shadow_shader_module_vert, nullptr);

	vmaDestroyBuffer(context.allocator, vk_vertex_buffer, vma_vertex_buffer_allocation);
	vmaDestroyBuffer(context.allocator, vk_index_buffer, vma_index_buffer_allocation);

	vkDestroyDescriptorPool(context.device, vk_descriptor_pool, nullptr);
	vkDestroyDescriptorSetLayout(context.device, vk_shadow_descriptor_set_layout, nullptr);
	vkDestroyDescriptorSetLayout(context.device, vk_scene_descriptor_set_layout, nullptr);
	vkDestroyDescriptorSetLayout(context.device, vk_model_descriptor_set_layout, nullptr);
	vmaDestroyBuffer(context.allocator, vk_scene_uniform_buffer, vma_scene_uniform_buffer_allocation);
	vmaDestroyBuffer(context.allocator, vk_model_uniform_buffer, vma_model_uniform_buffer_allocation);
	vmaDestroyBuffer(context.allocator, vk_floor_uniform_buffer, vma_floor_uniform_buffer_allocation);
	vmaDestroyBuffer(context.allocator, vk_point_lights_buffer, vma_point_lights_buffer_allocation);
	vmaDestroyBuffer(context.allocator, vk_spot_lights_buffer, vma_spot_lights_buffer_allocation);

	vkDestroySampler(context.device, vk_texture_sampler, nullptr);
	for (auto& tex : textures) {
			vkDestroyImageView(context.device, tex.image_view, nullptr);
			vmaDestroyImage(context.allocator, tex.image, tex.allocation);
		}
	vkDestroyDescriptorSetLayout(context.device, vk_texture_descriptor_set_layout, nullptr);
	vkDestroyCommandPool(context.device, vk_texture_command_pool, nullptr);

	vkDestroySampler(context.device, vk_shadow_sampler, nullptr);
	vkDestroyImageView(context.device, vk_shadow_map_image_view, nullptr);
	vmaDestroyImage(context.allocator, vk_shadow_map_image, vma_shadow_map_allocation);
}

void update([[maybe_unused]] double time) {
	ImGui::ShowDemoWindow();

	ImGui::Begin("Controls");

	ImGui::Checkbox("Orthographic projection", &use_orthographic);

	ImGui::SetNextItemWidth(300.0f);
	ImGui::SliderFloat3("Position", cube_position, -3.0f, 3.0f);

	ImGui::SetNextItemWidth(300.0f);
	ImGui::SliderFloat3("Rotation", cube_rotation, -180.0f, 180.0f);

	ImGui::SetNextItemWidth(300.0f);
	ImGui::SliderFloat3("Scale", cube_scale, 0.1f, 3.0f);

	ImGui::SetNextItemWidth(300.0f);
	ImGui::ColorEdit3("Color", cube_color);

	ImGui::Separator();
	ImGui::Text("Animation");
	ImGui::Checkbox("Play", &is_animating);
	ImGui::SetNextItemWidth(300.0f);
	ImGui::SliderFloat("Speed", &animation_speed, 0.0f, 5.0f);
	ImGui::SetNextItemWidth(300.0f);
	ImGui::SliderFloat("Radius", &animation_radius, 0.0f, 3.0f);

	ImGui::Separator();
	ImGui::Text("Camera");
	ImGui::SliderFloat3("Cam Pos", camera_pos, -10.0f, 10.0f);
	ImGui::SliderFloat("Cam FOV", &camera_fov, 10.0f, 90.0f);

	ImGui::Separator();
	ImGui::Text("Light");
	ImGui::SliderFloat3("Light Dir", light_dir, -1.0f, 1.0f);
	ImGui::ColorEdit3("Light Color", light_color);
	ImGui::SliderFloat("Intensity", &light_intensity, 0.0f, 5.0f);
	ImGui::ColorEdit3("Ambient", ambient_color);

	ImGui::Separator();
	ImGui::Text("Shadow");
	ImGui::SetNextItemWidth(300.0f);
	ImGui::SliderFloat("Shadow Ortho Size", &shadow_ortho_size, 1.0f, 30.0f);
	ImGui::SetNextItemWidth(300.0f);
	ImGui::SliderFloat("Depth Bias Constant", &shadow_depth_bias_constant, 0.0f, 10.0f);
	ImGui::SetNextItemWidth(300.0f);
	ImGui::SliderFloat("Depth Bias Slope", &shadow_depth_bias_slope, 0.0f, 10.0f);
	ImGui::Checkbox("Show shadow mask", &show_shadow_mask);
	ImGui::Checkbox("Shadow test: neutral material + sun", &shadow_test_mode);
	ImGui::Text("Shadow coverage: %.2f x %.2f world units",
	            2.0f * shadow_ortho_size, 2.0f * shadow_ortho_size);
	ImGui::Text("Map: %u x %u | World units / texel: %.5f",
	            SHADOW_MAP_SIZE, SHADOW_MAP_SIZE,
	            2.0f * shadow_ortho_size / float(SHADOW_MAP_SIZE));

	ImGui::Separator();
	ImGui::Text("Material");
	ImGui::ColorEdit3("Specular", material_specular);
	ImGui::SliderFloat("Shininess", &material_shininess, 1.0f, 256.0f);

	ImGui::Separator();
	ImGui::Text("Tricky Sampling");
	ImGui::Checkbox("Enable tricky sampling", &use_tricky_sampling);

	ImGui::Separator();
	ImGui::Text("Texture");

	std::vector<const char*> texture_names;
	for (auto& tex : textures) {
		texture_names.push_back(tex.name.c_str());
	}

	ImGui::SetNextItemWidth(300.0f);
	if (ImGui::Combo("Select", &current_texture_index,
	                 texture_names.data(), int(texture_names.size()))) {
	}

	ImGui::Separator();
	ImGui::Text("Point Lights");
	
	for (size_t i = 0; i < point_lights.size(); ++i) {
		ImGui::PushID(int(i));
		if (ImGui::TreeNode(("Light #" + std::to_string(i)).c_str())) {
			ImGui::SetNextItemWidth(300.0f);
			ImGui::SliderFloat3("Position", &point_lights[i].position.x, -5.0f, 5.0f);
			ImGui::ColorEdit3("Color", &point_lights[i].color.x);
			ImGui::SetNextItemWidth(300.0f);
			ImGui::SliderFloat("Intensity", &point_lights[i].color.w, 0.0f, 10.0f);
			
			if (ImGui::Button("Remove")) {
				point_lights.erase(point_lights.begin() + i);
			}
			ImGui::TreePop();
		}
		ImGui::PopID();
	}
	
	if (point_lights.size() < MAX_POINT_LIGHTS) {
		if (ImGui::Button("Add Point Light")) {
			PointLight new_light = {
				{ 0.0f, 3.0f, 0.0f, 1.0f },  // Позиция
				{ 1.0f, 1.0f, 1.0f, 5.0f }   // Белый свет
			};
			point_lights.push_back(new_light);
		}
	}

		ImGui::Separator();
	ImGui::Text("Spot Lights");

	for (size_t i = 0; i < spot_lights.size(); ++i) {
		ImGui::PushID(int(i) + 1000);
		if (ImGui::TreeNode(("Spot #" + std::to_string(i)).c_str())) {
			ImGui::SetNextItemWidth(300.0f);
			ImGui::SliderFloat3("Position", &spot_lights[i].position.x, -10.0f, 10.0f);
			ImGui::SetNextItemWidth(300.0f);
			ImGui::SliderFloat3("Direction", &spot_lights[i].direction.x, -1.0f, 1.0f);
			ImGui::ColorEdit3("Color", &spot_lights[i].color.x);
			ImGui::SetNextItemWidth(300.0f);
			ImGui::SliderFloat("Intensity", &spot_lights[i].color.w, 0.0f, 20.0f);
			ImGui::SetNextItemWidth(300.0f);
			ImGui::SliderFloat("Inner Angle", &spot_lights[i].inner_angle, 1.0f, 45.0f);
			ImGui::SetNextItemWidth(300.0f);
			ImGui::SliderFloat("Outer Angle", &spot_lights[i].outer_angle, 5.0f, 60.0f);

			glm::vec3 dir(spot_lights[i].direction);
			if (glm::dot(dir, dir) > 1e-8f) {
				dir = glm::normalize(dir);
			}
			spot_lights[i].direction = glm::vec4(dir, 0.0f);

			if (ImGui::Button("Remove")) {
				spot_lights.erase(spot_lights.begin() + i);
			}
			ImGui::TreePop();
		}
		ImGui::PopID();
	}

	if (spot_lights.size() < MAX_SPOT_LIGHTS) {
		if (ImGui::Button("Add Spot Light")) {
			SpotLight new_light = {
				glm::vec4(0.0f, 5.0f, 0.0f, 1.0f),
				glm::vec4(0.0f, -1.0f, 0.0f, 0.0f),
				glm::vec4(1.0f, 1.0f, 1.0f, 10.0f),
				glm::vec4(0.0f),
				15.0f,
				25.0f,
				{ 0.0f, 0.0f }
			};
			spot_lights.push_back(new_light);
		}
	}

	ImGui::End();

	const double current_time = time;
	const double delta_time = current_time - last_time;
	last_time = current_time;

	if (is_animating) {
		animation_time += float(delta_time) * animation_speed;
	}

	effect_time += float(delta_time);

	SceneUBO scene_ubo{};
	ModelUBO model_ubo{};

	// вращаем куб вокруг оси Y
	glm::mat4 model = glm::mat4(1.0f);

	// автоматическая позиция от анимации 
	float auto_pos_x = 0.0f;
	float auto_pos_z = 0.0f;
	float auto_rot_y = 0.0f;

	if (is_animating) {
		auto_pos_x = glm::cos(animation_time) * animation_radius;
		auto_pos_z = glm::sin(animation_time) * animation_radius;
		auto_rot_y = animation_time * 45.0f;
	}

	// позиция = слайдер + анимация
	model = glm::translate(model, glm::vec3(
		cube_position[0] + auto_pos_x,
		cube_position[1],
		cube_position[2] + auto_pos_z
	));

	// поворот = слайдер + анимация
	model = glm::rotate(model, glm::radians(cube_rotation[0]), glm::vec3(1.0f, 0.0f, 0.0f));
	model = glm::rotate(model, glm::radians(cube_rotation[1] + auto_rot_y), glm::vec3(0.0f, 1.0f, 0.0f));
	model = glm::rotate(model, glm::radians(cube_rotation[2]), glm::vec3(0.0f, 0.0f, 1.0f));

	// масштаб
	model = glm::scale(model, glm::vec3(cube_scale[0], cube_scale[1], cube_scale[2]));

	model_ubo.model = model;
	g_cube_model = model;
	model_ubo.albedo = glm::vec4(cube_color[0], cube_color[1], cube_color[2], material_shininess);
	model_ubo.specularColor = glm::vec4(material_specular[0], material_specular[1], material_specular[2], 1.0f);

	ModelUBO floor_ubo{};
	glm::mat4 floor_model = glm::mat4(1.0f);
	floor_model = glm::translate(floor_model, glm::vec3(0.0f, -0.5f, 0.0f));
	floor_model = glm::scale(floor_model, glm::vec3(10.0f, 0.05f, 10.0f));
	floor_ubo.model = floor_model;
	floor_ubo.albedo = glm::vec4(0.6f, 0.6f, 0.6f, 16.0f);
	floor_ubo.specularColor = glm::vec4(0.3f, 0.3f, 0.3f, 1.0f);
	g_floor_model = floor_model;
	memcpy(vma_floor_uniform_buffer_info.pMappedData, &floor_ubo, sizeof(floor_ubo));


	// View: камера смотрит на куб
	scene_ubo.view = glm::lookAtRH(glm::vec3(camera_pos[0], camera_pos[1], camera_pos[2]), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));

	// Projection: переключение между перспективной и ортографической
	const float aspect = float(graphics::internal::context.swapchain_extent.width) /
	                     float(graphics::internal::context.swapchain_extent.height);

	if (use_orthographic) {
		// ортографическая проекция
		const float ortho_size = 2.0f;  // половина высоты видимой области
		scene_ubo.proj = glm::orthoRH_ZO(-ortho_size * aspect, ortho_size * aspect,
		                      -ortho_size, ortho_size,
		                      -10.0f, 10.0f);
	} else {
		// перспективная проекция 
	scene_ubo.proj = glm::perspectiveRH_ZO(glm::radians(camera_fov), aspect, 0.1f, 10.0f);
	}

	scene_ubo.proj[1][1] *= -1.0f;

	scene_ubo.cameraPos = glm::vec4(camera_pos[0], camera_pos[1], camera_pos[2], 1.0f);
	scene_ubo.lightColor = glm::vec4(light_color[0], light_color[1], light_color[2], light_intensity);
	scene_ubo.ambientColor = glm::vec4(ambient_color[0], ambient_color[1], ambient_color[2], 1.0f);

	glm::vec3 scene_center(0.0f, 0.0f, 0.0f);
	glm::vec3 sun_dir(light_dir[0], light_dir[1], light_dir[2]);
	if (glm::dot(sun_dir, sun_dir) < 1e-8f) {
		sun_dir = glm::vec3(1.0f, -1.0f, 1.0f);
	}
	sun_dir = glm::normalize(sun_dir);
	scene_ubo.lightDir = glm::vec4(sun_dir, 0.0f);
	glm::vec3 sun_pos = scene_center - sun_dir * 20.0f;

	// Avoid a degenerate camera basis when the sun points straight up or down.
	glm::vec3 light_up = glm::abs(sun_dir.y) > 0.99f
		? glm::vec3(0.0f, 0.0f, 1.0f)
		: glm::vec3(0.0f, 1.0f, 0.0f);
	glm::mat4 light_view = glm::lookAtRH(
		sun_pos,
		scene_center,
		light_up
	);

	// Explicit Vulkan depth range [0, 1], independent of GLM build defines.
	glm::mat4 light_proj = glm::orthoRH_ZO(
		-shadow_ortho_size, shadow_ortho_size,
		-shadow_ortho_size, shadow_ortho_size,
		shadow_near_plane, shadow_far_plane
	);
	light_proj[1][1] *= -1.0f;  	

	light_view_proj = light_proj * light_view;
	scene_ubo.lightViewProj = light_view_proj;

	memcpy(vma_scene_uniform_buffer_info.pMappedData, &scene_ubo, sizeof(scene_ubo));
	memcpy(vma_model_uniform_buffer_info.pMappedData, &model_ubo, sizeof(model_ubo));
	if (!point_lights.empty()) {
		memcpy(vma_point_lights_buffer_info.pMappedData, point_lights.data(),
		       point_lights.size() * sizeof(PointLight));
	}

	//подготавливаем данные для GPU
	std::vector<SpotLightGPU> gpu_spot_lights;
	gpu_spot_lights.reserve(spot_lights.size());
	for (auto& sl : spot_lights) {
		SpotLightGPU gpu_sl;
		gpu_sl.position = sl.position;
		gpu_sl.direction = sl.direction;
		gpu_sl.color = sl.color;
		gpu_sl.params.x = glm::cos(glm::radians(sl.inner_angle));
		gpu_sl.params.y = glm::cos(glm::radians(sl.outer_angle));
		gpu_sl.params.z = 0.0f;
		gpu_sl.params.w = 0.0f;
		gpu_spot_lights.push_back(gpu_sl);
	}
	if (!gpu_spot_lights.empty()) {
		memcpy(vma_spot_lights_buffer_info.pMappedData, gpu_spot_lights.data(),
		       gpu_spot_lights.size() * sizeof(SpotLightGPU));
	}

	// No-op for coherent allocations; required for other host-visible memory.
	const auto allocator = graphics::internal::context.allocator;
	vmaFlushAllocation(allocator, vma_scene_uniform_buffer_allocation, 0, VK_WHOLE_SIZE);
	vmaFlushAllocation(allocator, vma_model_uniform_buffer_allocation, 0, VK_WHOLE_SIZE);
	vmaFlushAllocation(allocator, vma_floor_uniform_buffer_allocation, 0, VK_WHOLE_SIZE);
	vmaFlushAllocation(allocator, vma_point_lights_buffer_allocation, 0, VK_WHOLE_SIZE);
	vmaFlushAllocation(allocator, vma_spot_lights_buffer_allocation, 0, VK_WHOLE_SIZE);
}

void transitionImageLayout(VkCommandBuffer cmd, VkImage image,
                            VkImageLayout old_layout, VkImageLayout new_layout,
                            VkPipelineStageFlags2 src_stage, VkAccessFlags2 src_access,
                            VkPipelineStageFlags2 dst_stage, VkAccessFlags2 dst_access) {
    const VkImageMemoryBarrier2 barrier = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = src_stage,
        .srcAccessMask = src_access,
        .dstStageMask = dst_stage,
        .dstAccessMask = dst_access,
        .oldLayout = old_layout,
        .newLayout = new_layout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = image,
        .subresourceRange = {
            .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,
            .baseMipLevel = 0, .levelCount = 1,
            .baseArrayLayer = 0, .layerCount = 1,
        },
    };
    const VkDependencyInfo dep = {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &barrier,
    };
    vkCmdPipelineBarrier2(cmd, &dep);
}

void renderShadowPass(VkCommandBuffer cmd, const glm::mat4& cube_model, const glm::mat4& floor_model) {
    // 1) Первый кадр: UNDEFINED; последующие кадры: SHADER_READ_ONLY.
    // DEPTH_STENCIL_ATTACHMENT_OPTIMAL works without separateDepthStencilLayouts.
    static bool shadow_map_initialized = false;
    transitionImageLayout(cmd, vk_shadow_map_image,
        shadow_map_initialized ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED,
        VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
        shadow_map_initialized ? VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT : VK_PIPELINE_STAGE_2_NONE,
        shadow_map_initialized ? VK_ACCESS_2_SHADER_READ_BIT : VK_ACCESS_2_NONE,
        VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
        VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);

    // 2) dynamic rendering
    const VkRenderingAttachmentInfo depth_attachment = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = vk_shadow_map_image_view,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = { .depthStencil = { 1.0f, 0 } },
    };

    const VkRenderingInfo rendering_info = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = { .offset = {0,0}, .extent = {SHADOW_MAP_SIZE, SHADOW_MAP_SIZE} },
        .layerCount = 1,
        .colorAttachmentCount = 0,
        .pColorAttachments = nullptr,
        .pDepthAttachment = &depth_attachment,
        .pStencilAttachment = nullptr,
    };

    vkCmdBeginRendering(cmd, &rendering_info);

    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, vk_shadow_pipeline);
    // This pipeline enables VK_DYNAMIC_STATE_DEPTH_BIAS.
    vkCmdSetDepthBias(cmd, shadow_depth_bias_constant, 0.0f, shadow_depth_bias_slope);

    const VkDeviceSize offsets[] = { 0 };
    vkCmdBindVertexBuffers(cmd, 0, 1, &vk_vertex_buffer, offsets);
    vkCmdBindIndexBuffer(cmd, vk_index_buffer, 0, VK_INDEX_TYPE_UINT32);

    // Куб
    struct ShadowPush { glm::mat4 lightViewProj; glm::mat4 model; } push;
    push.lightViewProj = light_view_proj;
    push.model = cube_model;
    vkCmdPushConstants(cmd, vk_shadow_pipeline_layout,
                       VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(push), &push);
    vkCmdDrawIndexed(cmd, index_count, 1, 0, 0, 0);

    // Пол
    push.model = floor_model;
    vkCmdPushConstants(cmd, vk_shadow_pipeline_layout,
                       VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(push), &push);
    vkCmdDrawIndexed(cmd, index_count, 1, 0, 0, 0);

    vkCmdEndRendering(cmd);

    // 3) Переход обратно: DEPTH_ATTACHMENT → SHADER_READ_ONLY
    transitionImageLayout(cmd, vk_shadow_map_image,
        VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
        VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
        VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
        VK_ACCESS_2_SHADER_READ_BIT);
    shadow_map_initialized = true;
}

void render(const graphics::internal::FrameData& fd) {
	renderShadowPass(fd.command_buffer, g_cube_model, g_floor_model);

	const VkClearValue clear_values[] = {
		{ .color = {{0.1f, 0.4f, 0.8f, 1.0f}} },
		{ .depthStencil = {1.0f, 0} },
	};

	const VkRenderPassBeginInfo render_pass_begin = {
		.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
		.renderPass = fd.render_pass,
		.framebuffer = fd.framebuffer,
		.renderArea = { .extent = fd.extent },
		.clearValueCount = 2,
		.pClearValues = clear_values,
	};

	vkCmdBeginRenderPass(fd.command_buffer, &render_pass_begin, VK_SUBPASS_CONTENTS_INLINE);

	vkCmdBindPipeline(fd.command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk_pipeline);

	const VkDeviceSize offsets[] = { 0 };
	vkCmdBindVertexBuffers(fd.command_buffer, 0, 1, &vk_vertex_buffer, offsets);
	vkCmdBindIndexBuffer(fd.command_buffer, vk_index_buffer, 0, VK_INDEX_TYPE_UINT32);

	PushConstants pc{};
	pc.time = effect_time;
	pc.useTricky = use_tricky_sampling ? 1u : 0u;
	pc.pointLightCount = static_cast<uint32_t>(point_lights.size());
	pc.spotLightCount = static_cast<uint32_t>(spot_lights.size());
	pc.showShadowMask = show_shadow_mask ? 1u : 0u;
	pc.shadowTestMode = shadow_test_mode ? 1u : 0u;
	vkCmdPushConstants(fd.command_buffer, vk_pipeline_layout,
	                   VK_SHADER_STAGE_FRAGMENT_BIT,
	                   0, sizeof(PushConstants), &pc);

	{
		const VkDescriptorSet sets[] = {
			vk_scene_descriptor_set,
			vk_model_descriptor_set,
			textures[current_texture_index].descriptor_set,
			vk_shadow_descriptor_set,
		};
		vkCmdBindDescriptorSets(fd.command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk_pipeline_layout, 0, 4, sets, 0, nullptr);
		vkCmdDrawIndexed(fd.command_buffer, index_count, 1, 0, 0, 0);
	}

	{
		const VkDescriptorSet sets[] = {
			vk_scene_descriptor_set,
			vk_floor_descriptor_set,
			textures[current_texture_index].descriptor_set,
			vk_shadow_descriptor_set,
		};
		vkCmdBindDescriptorSets(fd.command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk_pipeline_layout, 0, 4, sets, 0, nullptr);
		vkCmdDrawIndexed(fd.command_buffer, index_count, 1, 0, 0, 0);
	}

	vkCmdEndRenderPass(fd.command_buffer);
}

} // namespace application

