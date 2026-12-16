#include "Manager/FTSpineLoader.h"

#include "spine/Extension.h"

#include "ResourceSystem/FTTexture.h"
#include "ResourceSystem/Sprite/FTSprite.h"
#include "Manager/ResourceManager.h"

/// @brief Creates the Spine extension used for filesystem and allocation services.
/// @return Creates the Spine extension used for filesystem and allocation services.
spine::SpineExtension* spine::getDefaultExtension()
{
	// One process-lifetime extension. A heap new stays allocated through the pre-unload CRT dump.
	static spine::DefaultSpineExtension extension;
	return &extension;
}

namespace DX11
{
	using namespace Common;
	using namespace Core;
	using namespace spine;
	/// @brief Parses a Spine skeleton description using the associated atlas.
	/// @param filename Filename used to read or write the resource.
	/// @param atlas Spine atlas associated with the skeleton or texture.
	/// @param scale Scale factor applied to the content.
	/// @return Parsed skeleton data, or nullptr when the file cannot be read.
	SkeletonData* FTSpineLoader::ReadSkeletonJsonData(const String& filename, Atlas* atlas, float scale)
	{
		if (!atlas)
			return nullptr;

		SkeletonJson json(*atlas);
		json.setScale(scale);
		SkeletonData* skeletonData = json.readSkeletonDataFile(filename);
		if (!skeletonData)
		{
			const char* error = json.getError().buffer();
			printf("%s\n", error ? error : "Failed to read skeleton data");
			return nullptr;
		}
		return skeletonData;
	}

	/// @brief Loads the texture required by the Spine atlas.
	/// @param page Spine atlas page whose texture is processed.
	/// @param path Filesystem path of the resource or project.
	void FTSpineLoader::load(AtlasPage& page, const String& path)
	{
		if (!path.buffer() || !path.buffer()[0])
			return;

		Common::FTDS::String fileName = ExtractFileName(path.buffer());
		fileName.ExtractFromLast("/");
		if (fileName.IsEmpty())
			return;

		DX11::FTSprite* sprite = DX11::ResourceManager::GetInstance()->GetSprite(fileName);
		if (!sprite)
			return;

		DX11::FTTexture* texture = sprite->GetTexture();
		if (!texture)
			return;

		/*if (page.magFilter == TextureFilter_Linear) texture->setSmooth(true);
		if (page.uWrap == TextureWrap_Repeat && page.vWrap == TextureWrap_Repeat) texture->setRepeated(true);*/

		page.texture = texture;
	}

	/// @brief Releases the texture associated with a Spine atlas page.
	/// @param texture Texture resource used by the operation.
	void FTSpineLoader::unload(void* texture)
	{
		texture = nullptr;
	}
	/// @brief Initializes the renderer used to load Spine atlas textures.
	/// @note Initializes the :FTSpineLoader base or delegates to its constructor.
	FTSpineLoader::FTSpineLoader()
	{
		spine::SpineExtension::setInstance(spine::getDefaultExtension());
	}
} // namespace DX11
