#ifndef GAME_CLIENT_COMPONENTS_ERO_PACK_H
#define GAME_CLIENT_COMPONENTS_ERO_PACK_H

#include <base/hash.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>

namespace EroPack
{
	constexpr size_t MaxSize = 32 * 1024 * 1024;
	constexpr std::string_view Magic = "EROPACK1";

	// No filenames or archive extraction. Each block is assigned by the typed manifest.
	inline bool Append(std::string &Out, std::string_view Data, size_t Limit)
	{
		if(Data.empty() || Data.size() > Limit || Out.size() + 4 + Data.size() + SHA256_DIGEST_LENGTH > MaxSize)
			return false;
		for(int Shift = 24; Shift >= 0; Shift -= 8)
			Out.push_back(char((Data.size() >> Shift) & 255));
		Out.append(Data);
		return true;
	}

	inline bool Take(std::string_view &Input, std::string &Data, size_t Limit)
	{
		if(Input.size() < 4)
			return false;
		uint32_t Length = 0;
		for(int I = 0; I < 4; ++I)
			Length = (Length << 8) | uint8_t(Input[I]);
		if(!Length || Length > Limit || Length > Input.size() - 4)
			return false;
		Data.assign(Input.substr(4, Length));
		Input.remove_prefix(4 + Length);
		return true;
	}

	inline void Seal(std::string &Data)
	{
		const auto Hash = sha256(Data.data(), Data.size());
		Data.append(reinterpret_cast<const char *>(Hash.data), SHA256_DIGEST_LENGTH);
	}

	inline bool Open(std::string_view &Input)
	{
		if(Input.size() > MaxSize || Input.size() < Magic.size() + SHA256_DIGEST_LENGTH || !Input.starts_with(Magic))
			return false;
		const auto Payload = Input.substr(0, Input.size() - SHA256_DIGEST_LENGTH);
		const auto Hash = sha256(Payload.data(), Payload.size());
		if(Input.substr(Payload.size()) != std::string_view(reinterpret_cast<const char *>(Hash.data), SHA256_DIGEST_LENGTH))
			return false;
		Input = Payload.substr(Magic.size());
		return true;
	}
}
#endif
