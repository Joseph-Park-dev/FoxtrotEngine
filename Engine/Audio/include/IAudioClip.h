#pragma once

namespace Audio
{
	/// @brief Renderer-neutral sound clip playback contract; WinAudio implements this on FTSound.
	class IAudioClip
	{
	public:
		virtual void Play()					   = 0;
		virtual void Stop()					   = 0;
		virtual void SetVolume(float volume) = 0;
		virtual ~IAudioClip()				   = default;
	};
} // namespace Audio