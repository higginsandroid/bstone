/*
BStone: Unofficial source port of Blake Stone: Aliens of Gold and Blake Stone: Planet Strike
Copyright (c) 2013-2024 Boris I. Bendovsky (bibendovsky@hotmail.com) and Contributors
SPDX-License-Identifier: MIT
*/

// Detail maps (relief, roughness, metal, glow) of external textures for RTX Remix.

#include "bstone_remix_external_mod.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

#define XXH_INLINE_ALL
#include "xxhash/xxhash.h"

#include "bstone_exception.h"
#include "bstone_file.h"
#include "bstone_fs.h"
#include "bstone_fs_utils.h"
#include "bstone_image_decoder.h"
#include "bstone_rgb8.h"

#include "id_ca.h"

namespace bstone {

namespace {

using Bytes = std::vector<std::uint8_t>;

enum class MapType
{
	normal_gl,
	normal_dx,
	height,
	roughness,
	metallic,
	emissive,
};

struct MapInfo
{
	MapType type;
	const char* suffix;
	const char* usda_input;
};

constexpr MapInfo map_infos[] =
{
	// The first normal map found wins.
	{MapType::normal_gl, "_normal_gl", "normalmap_texture"},
	{MapType::normal_dx, "_normal_dx", "normalmap_texture"},
	{MapType::height, "_height", "height_texture"},
	{MapType::roughness, "_roughness", "reflectionroughness_texture"},
	{MapType::metallic, "_metallic", "metallic_texture"},
	{MapType::emissive, "_emissive", "emissive_mask_texture"},
};

struct ImageFile
{
	std::string path;
	std::uint64_t hash;
};

struct Map
{
	const MapInfo* info;
	ImageFile file;
};

struct ExternalTexture
{
	ImageFile file;
	std::vector<Map> maps;
};

struct Image
{
	int width;
	int height;
	Rgba8Buffer pixels;
};

struct Vec3
{
	float x;
	float y;
	float z;
};

constexpr auto texture_dir_name = "textures";
constexpr auto signature_prefix = "# Signature: ";

// Raise it when the files that the mod is made of change, to make them anew.
constexpr auto format_version = std::uint64_t{1};

// ==========================================================================

std::string to_hex(std::uint64_t value)
{
	char chars[17];
	std::snprintf(chars, sizeof(chars), "%016llX", static_cast<unsigned long long>(value));
	return chars;
}

bool read_file(const std::string& path, Bytes& bytes)
{
	auto file = File{};

	if (!file.open(path.c_str(), file_flags_shared))
	{
		return false;
	}

	bytes.resize(static_cast<std::size_t>(file.get_size()));
	return !bytes.empty() && file.read_exactly(bytes.data(), static_cast<std::intptr_t>(bytes.size()));
}

// An interrupted write must not leave a file that looks complete.
void write_file(const std::string& path, const void* data, std::size_t size)
{
	const auto temp_path = path + ".tmp";

	{
		const auto file = File{temp_path.c_str(), file_flags_create | file_flags_truncate};

		if (!file.write_exactly(data, static_cast<std::intptr_t>(size)))
		{
			BSTONE_THROW_DYNAMIC_SOURCE(("Failed to write \"" + temp_path + "\".").c_str());
		}
	}

	fs_utils::rename_with_overwrite(temp_path, path);
}

// Looks for an image in the same order as the texture manager.
bool find_image(const std::string& mod_path, const std::string& data_path, const char* suffix, ImageFile& image_file)
{
	auto bytes = Bytes{};

	for (const auto extension : {".png", ".bmp"})
	{
		for (const auto path : {&mod_path, &data_path})
		{
			if (path->empty())
			{
				continue;
			}

			image_file.path = *path + suffix + extension;

			if (read_file(image_file.path, bytes))
			{
				image_file.hash = XXH3_64bits(bytes.data(), bytes.size());
				return true;
			}
		}
	}

	return false;
}

std::vector<ExternalTexture> find_textures(int wall_count, int sprite_count)
{
	auto textures = std::vector<ExternalTexture>{};
	auto mod_path = std::string{};
	auto data_path = std::string{};

	for (auto i = 0; i < wall_count + sprite_count; ++i)
	{
		const auto is_wall = i < wall_count;

		if (is_wall)
		{
			ca_make_wall_resource_path_name(i, data_path, mod_path);
		}
		else
		{
			ca_make_sprite_resource_path_name(i - wall_count, data_path, mod_path);
		}

		auto texture = ExternalTexture{};

		if (!find_image(mod_path, data_path, "", texture.file))
		{
			continue;
		}

		for (const auto& info : map_infos)
		{
			// Sprites turn to the viewer, so depth inside of them looks wrong.
			if (info.type == MapType::height && !is_wall)
			{
				continue;
			}

			const auto is_same_input = [&info](const Map& map) { return map.info->usda_input == info.usda_input; };

			if (std::any_of(texture.maps.cbegin(), texture.maps.cend(), is_same_input))
			{
				continue;
			}

			auto map = Map{&info, {}};

			if (find_image(mod_path, data_path, info.suffix, map.file))
			{
				texture.maps.emplace_back(std::move(map));
			}
		}

		if (!texture.maps.empty())
		{
			textures.emplace_back(std::move(texture));
		}
	}

	return textures;
}

std::string get_signature(const std::vector<ExternalTexture>& textures)
{
	auto hashes = std::vector<std::uint64_t>{format_version};

	for (const auto& texture : textures)
	{
		hashes.emplace_back(texture.file.hash);

		for (const auto& map : texture.maps)
		{
			hashes.emplace_back(static_cast<std::uint64_t>(map.info->type));
			hashes.emplace_back(map.file.hash);
		}
	}

	return to_hex(XXH3_64bits(hashes.data(), hashes.size() * sizeof(hashes[0])));
}

Image decode_image(const std::string& path)
try {
	auto bytes = Bytes{};

	if (!read_file(path, bytes))
	{
		BSTONE_THROW_STATIC_SOURCE("Failed to read the file.");
	}

	const auto is_png = path.compare(path.size() - 4, 4, ".png") == 0;
	const auto decoder = make_image_decoder(is_png ? ImageDecoderType::png : ImageDecoderType::bmp);
	auto image = Image{};
	decoder->decode(bytes.data(), static_cast<int>(bytes.size()), image.width, image.height, image.pixels);
	return image;
} BSTONE_END_FUNC_CATCH_ALL_THROW_NESTED

// RTX Remix tells textures apart by the hash of the pixels that the Direct3D 9 renderer uploads.
std::uint64_t get_remix_hash(const Image& image)
{
	auto bytes = Bytes{};
	const auto pixel_count = static_cast<std::size_t>(image.width) * image.height;
	bytes.reserve(pixel_count * 4);

	for (auto i = std::size_t{}; i < pixel_count; ++i)
	{
		const auto& pixel = image.pixels[i];
		bytes.insert(bytes.end(), {pixel.b_, pixel.g_, pixel.r_, pixel.a_});
	}

	return XXH3_64bits(bytes.data(), bytes.size());
}

Vec3 normalize(const Vec3& v)
{
	const auto length = std::sqrt((v.x * v.x) + (v.y * v.y) + (v.z * v.z));
	return length > 0.0F ? Vec3{v.x / length, v.y / length, v.z / length} : Vec3{0.0F, 0.0F, 1.0F};
}

Vec3 decode_pixel(MapType type, const Rgba8& pixel)
{
	const auto color = Vec3{pixel.r_ / 255.0F, pixel.g_ / 255.0F, pixel.b_ / 255.0F};

	switch (type)
	{
		case MapType::normal_gl:
		case MapType::normal_dx:
			{
				// Y goes down the picture.
				const auto y = (color.y * 2.0F) - 1.0F;

				return normalize(Vec3{
					(color.x * 2.0F) - 1.0F,
					type == MapType::normal_gl ? -y : y,
					std::max((color.z * 2.0F) - 1.0F, 0.0F)});
			}

		case MapType::emissive:
			return color;

		default:
			return Vec3{color.x, color.x, color.x};
	}
}

// Averages four pixels.
Vec3 combine_pixels(MapType type, const std::array<Vec3, 4>& pixels)
{
	auto result = Vec3{};

	if (type == MapType::height)
	{
		// RTX Remix looks for the surface from above, so a smaller level must not lie below a bigger one.
		for (const auto& pixel : pixels)
		{
			result.x = std::max(result.x, pixel.x);
		}

		return Vec3{result.x, result.x, result.x};
	}

	for (const auto& pixel : pixels)
	{
		result.x += pixel.x / 4.0F;
		result.y += pixel.y / 4.0F;
		result.z += pixel.z / 4.0F;
	}

	return type == MapType::normal_gl || type == MapType::normal_dx ? normalize(result) : result;
}

void encode_pixel(MapType type, Vec3 pixel, Bytes& bytes)
{
	if (type == MapType::normal_gl || type == MapType::normal_dx)
	{
		// RTX Remix wants octahedral normals of the upper hemisphere.
		const auto sum = std::abs(pixel.x) + std::abs(pixel.y) + pixel.z;
		const auto x = pixel.x / sum;
		const auto y = pixel.y / sum;
		pixel = Vec3{((x + y) * 0.5F) + 0.5F, ((x - y) * 0.5F) + 0.5F, 0.0F};
	}

	for (const auto value : {pixel.x, pixel.y, pixel.z, 1.0F})
	{
		bytes.emplace_back(static_cast<std::uint8_t>(std::min(std::max(value, 0.0F), 1.0F) * 255.0F + 0.5F));
	}
}

// Uncompressed DDS with all mipmaps.
Bytes make_dds(MapType type, const Image& image)
{
	auto width = image.width;
	auto height = image.height;
	auto level_count = 1;

	while ((std::max(width, height) >> level_count) > 0)
	{
		++level_count;
	}

	const std::uint32_t header[] =
	{
		0x20534444, // "DDS "
		124, 0x2100F, // Size and the fields in use: size, pitch, pixel format, mipmaps.
		static_cast<std::uint32_t>(height), static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(width * 4),
		0, static_cast<std::uint32_t>(level_count),
		0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		32, 4, 0x30315844, 0, 0, 0, 0, 0, // Pixel format: "DX10".
		0x401008, 0, 0, 0, 0, // Capabilities: texture with mipmaps.
		28, 3, 0, 1, 0, // DXGI_FORMAT_R8G8B8A8_UNORM, 2D, one image.
	};

	static_assert(sizeof(header) == 4 + 124 + 20, "Wrong size of the header.");

	auto pixels = std::vector<Vec3>(static_cast<std::size_t>(width) * height);

	for (auto i = std::size_t{}; i < pixels.size(); ++i)
	{
		pixels[i] = decode_pixel(type, image.pixels[i]);
	}

	auto bytes = Bytes{};
	const auto header_bytes = reinterpret_cast<const std::uint8_t*>(header);
	bytes.reserve(sizeof(header) + (pixels.size() * 6));
	bytes.assign(header_bytes, header_bytes + sizeof(header));

	for (auto level = 0; level < level_count; ++level)
	{
		if (level > 0)
		{
			const auto old_width = width;
			const auto old_height = height;
			width = std::max(width / 2, 1);
			height = std::max(height / 2, 1);

			// In place, as a pixel never lands behind the ones that are still to be read.
			auto dst = std::size_t{};

			for (auto y = 0; y < height; ++y)
			{
				const auto row_1 = pixels.data() + (static_cast<std::size_t>(y * 2) * old_width);
				const auto row_2 = y * 2 + 1 < old_height ? row_1 + old_width : row_1;

				for (auto x = 0; x < width; ++x)
				{
					const auto x_1 = x * 2;
					const auto x_2 = std::min(x_1 + 1, old_width - 1);
					pixels[dst++] = combine_pixels(type, {{row_1[x_1], row_1[x_2], row_2[x_1], row_2[x_2]}});
				}
			}

			pixels.resize(dst);
		}

		for (const auto& pixel : pixels)
		{
			encode_pixel(type, pixel, bytes);
		}
	}

	return bytes;
}

std::string get_dds_name(const Map& map)
{
	return to_hex(map.file.hash) + map.info->suffix + ".dds";
}

std::string make_usda_material(std::uint64_t remix_hash, const std::vector<const Map*>& maps)
{
	const auto name = "mat_" + to_hex(remix_hash);

	auto usda =
		"\t\tdef Material \"" + name + "\"\n"
		"\t\t{\n"
		"\t\t\ttoken outputs:mdl:surface.connect = </RootNode/Looks/" + name + "/Shader.outputs:out>\n"
		"\n"
		"\t\t\tdef Shader \"Shader\"\n"
		"\t\t\t{\n"
		"\t\t\t\tuniform token info:implementationSource = \"sourceAsset\"\n"
		"\t\t\t\tuniform asset info:mdl:sourceAsset = @AperturePBR_Opacity.mdl@\n"
		"\t\t\t\tuniform token info:mdl:sourceAsset:subIdentifier = \"AperturePBR_Opacity\"\n";

	for (const auto map : maps)
	{
		usda += std::string{"\t\t\t\tasset inputs:"} + map->info->usda_input +
			" = @./" + texture_dir_name + "/" + get_dds_name(*map) + "@\n";

		if (map->info->type == MapType::height)
		{
			usda += "\t\t\t\tfloat inputs:displace_in = 0.018\n";
		}
		else if (map->info->type == MapType::emissive)
		{
			usda += "\t\t\t\tbool inputs:enable_emission = 1\n";
			usda += "\t\t\t\tfloat inputs:emissive_intensity = 5\n";
		}
	}

	usda +=
		"\t\t\t\ttoken outputs:out\n"
		"\t\t\t}\n"
		"\t\t}\n";

	return usda;
}

// Removes the textures of the old mod that the new one doesn't use.
void remove_old_textures(const std::string& mod_dir, const std::string& old_usda, const std::string& usda)
{
	const auto prefix = std::string{"@./"} + texture_dir_name + "/";

	for (auto begin = old_usda.find(prefix); begin != std::string::npos; begin = old_usda.find(prefix, begin + 1))
	{
		const auto name_begin = begin + prefix.size();
		const auto name = old_usda.substr(name_begin, old_usda.find('@', name_begin) - name_begin);

		if (usda.find(name) == std::string::npos && name.find_first_of("/\\") == std::string::npos)
		{
			const auto path = fs_utils::append_path(fs_utils::append_path(mod_dir, texture_dir_name), name);
			fs::remove_if_exists(path.c_str());
		}
	}
}

} // namespace

// ==========================================================================

void update_remix_external_mod(
	const std::string& mod_dir,
	int wall_count,
	int sprite_count,
	Logger& logger)
try {
	const auto usda_path = fs_utils::append_path(mod_dir, "mod.usda");
	const auto textures = find_textures(wall_count, sprite_count);

	auto old_bytes = Bytes{};
	const auto is_old = read_file(usda_path, old_bytes);
	const auto old_usda = is_old ? std::string{old_bytes.cbegin(), old_bytes.cend()} : std::string{};

	if (textures.empty())
	{
		if (is_old)
		{
			fs::remove(usda_path.c_str());
			remove_old_textures(mod_dir, old_usda, "");
		}

		return;
	}

	const auto signature = signature_prefix + get_signature(textures) + "\n";

	if (old_usda.find(signature) != std::string::npos)
	{
		return;
	}

	logger.log_information("Preparing the detail maps of external textures for RTX Remix. It may take a while.");

	const auto texture_dir = fs_utils::append_path(mod_dir, texture_dir_name);
	fs::create_directories(texture_dir.c_str());

	auto usda =
		"#usda 1.0\n"
		"(\n"
		"\tdefaultPrim = \"RootNode\"\n"
		"\tmetersPerUnit = 1\n"
		"\tupAxis = \"Z\"\n"
		")\n"
		"\n"
		"# Made by BStone. It overwrites any changes.\n" +
		signature +
		"\n"
		"def Xform \"RootNode\"\n"
		"{\n"
		"\tdef Scope \"Looks\"\n"
		"\t{\n";

	auto remix_hashes = std::vector<std::uint64_t>{};

	for (const auto& texture : textures)
	{
		auto path = texture.file.path;

		try
		{
			const auto remix_hash = get_remix_hash(decode_image(path));

			// RTX Remix can't tell equal pictures apart, and a mod can't hold a name twice.
			if (std::find(remix_hashes.cbegin(), remix_hashes.cend(), remix_hash) != remix_hashes.cend())
			{
				logger.log_warning(("Skipped the detail maps of \"" + path + "\". Another picture looks the same.").c_str());
				continue;
			}

			auto maps = std::vector<const Map*>{};

			for (const auto& map : texture.maps)
			{
				path = map.file.path;
				const auto dds_path = fs_utils::append_path(texture_dir, get_dds_name(map));

				if (!fs::is_regular_file_exists(dds_path.c_str()))
				{
					const auto dds = make_dds(map.info->type, decode_image(path));
					write_file(dds_path, dds.data(), dds.size());
				}

				maps.emplace_back(&map);
			}

			usda += make_usda_material(remix_hash, maps);
			remix_hashes.emplace_back(remix_hash);
		}
		catch (...)
		{
			logger.log_warning(("Skipped the detail maps of an external texture. Failed to convert \"" + path + "\".").c_str());
		}
	}

	usda += "\t}\n}\n";
	write_file(usda_path, usda.data(), usda.size());
	remove_old_textures(mod_dir, old_usda, usda);

	logger.log_information(("Textures with detail maps: " + std::to_string(remix_hashes.size())).c_str());
} BSTONE_END_FUNC_CATCH_ALL_THROW_NESTED

} // namespace bstone
