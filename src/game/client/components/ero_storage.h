#ifndef GAME_CLIENT_COMPONENTS_ERO_STORAGE_H
#define GAME_CLIENT_COMPONENTS_ERO_STORAGE_H
#include <engine/shared/jobs.h>

#include <cstddef>
#include <type_traits>
#include <vector>
class IStorage;
namespace EroStorage
{
	// Jobs are non-abortable. The engine drains them before GameClient::OnShutdown.
	// Each owner retains one job, never mutates its snapshot and reads results only after Done().
	struct CWrite final : public IJob
	{
		IStorage *m_pStorage;
		const char *m_pFile;
		std::vector<unsigned char> m_vBytes;
		bool m_Ok = false;
		CWrite(IStorage *pStorage, const char *pFile) : m_pStorage(pStorage), m_pFile(pFile) {}
		template<typename T>
		void Append(const T &Value)
		{
			static_assert(std::is_trivially_copyable_v<T>);
			const auto *p = reinterpret_cast<const unsigned char *>(&Value);
			m_vBytes.insert(m_vBytes.end(), p, p + sizeof(T));
		}
		void Run() override;
	};
	bool Replace(IStorage *pStorage, const char *pTemp, const char *pPath);
	bool Write(IStorage *pStorage, const char *pPath, const void *pBytes, size_t Size);
}
#endif
