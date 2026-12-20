#include "ero_storage.h"

#include <base/io.h>
#include <base/str.h>
#include <base/types.h>
#include <base/windows.h>

#include <engine/storage.h>
#if defined(CONF_FAMILY_WINDOWS)
#include <windows.h>
#endif
namespace EroStorage
{
	bool Replace(IStorage *S, const char *Tmp, const char *Path)
	{
#if defined(CONF_FAMILY_WINDOWS)
		// fs_rename may delete a locked destination on retry. Never remove the last good copy.
		char From[IO_MAX_PATH_LENGTH], To[IO_MAX_PATH_LENGTH];
		S->GetCompletePath(IStorage::TYPE_SAVE, Tmp, From, sizeof(From));
		S->GetCompletePath(IStorage::TYPE_SAVE, Path, To, sizeof(To));
		return MoveFileExW(windows_utf8_to_wide(From).c_str(), windows_utf8_to_wide(To).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
		return S->RenameFile(Tmp, Path, IStorage::TYPE_SAVE);
#endif
	}
	bool Write(IStorage *S, const char *Path, const void *Bytes, size_t Size)
	{
		char Tmp[96];
		str_format(Tmp, sizeof(Tmp), "%s.tmp", Path);
		auto F = S->OpenFile(Tmp, IOFLAG_WRITE, IStorage::TYPE_SAVE);
		if(!F)
			return false;
		bool Ok = io_write(F, Bytes, Size) == Size && !io_error(F) && io_sync(F) == 0;
		Ok = io_close(F) == 0 && Ok;
		if(!Ok)
		{
			S->RemoveFile(Tmp, IStorage::TYPE_SAVE);
			return false;
		}
		return Replace(S, Tmp, Path);
	}
	void CWrite::Run() { m_Ok = Write(m_pStorage, m_pFile, m_vBytes.data(), m_vBytes.size()); }
}
