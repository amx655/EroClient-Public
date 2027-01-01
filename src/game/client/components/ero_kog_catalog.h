#ifndef GAME_CLIENT_COMPONENTS_ERO_KOG_CATALOG_H
#define GAME_CLIENT_COMPONENTS_ERO_KOG_CATALOG_H
#include <base/io.h>
#include <base/str.h>
#include <base/time.h>
#include <engine/storage.h>
#include <charconv>
#include <map>
#include <memory>
#include <string>
#include <string_view>

namespace EroFinish
{
	struct CMapInfo
	{
		std::string m_Category, m_Author;
		int m_Stars = 0, m_Cost = 0;
	};
	struct CCatalog
	{
		std::map<std::string, CMapInfo, std::less<>> m_Maps;
		int64_t m_Fetched = 0;
		bool Fresh() const
		{
			auto Age = time_timestamp() - m_Fetched;
			return Age >= 0 && Age < 86400;
		}
	};
	using CatalogPtr = std::shared_ptr<const CCatalog>;
	inline CatalogPtr Catalog;
	inline constexpr const char *CatalogFile = "finish-cards/kog-catalog-v1.cache";
	inline std::string_view Take(std::string_view &S, std::string_view Open, std::string_view Close)
	{
		auto Start = S.find(Open);
		if(Start == S.npos)
			return {};
		S.remove_prefix(Start + Open.size());
		auto End = S.find(Close);
		if(End == S.npos)
			return {};
		auto Part = S.substr(0, End);
		S.remove_prefix(End + Close.size());
		return Part;
	}
	inline std::string Plain(std::string_view S)
	{
		if(S.size() > 512 || S.find_first_of("<>\r\n") != S.npos)
			return {};
		std::string Out;
		while(!S.empty())
		{
			if(S.front() != '&')
			{
				Out += S.front();
				S.remove_prefix(1);
				continue;
			}
			if(S.starts_with("&amp;"))
			{
				Out += '&';
				S.remove_prefix(5);
			}
			else if(S.starts_with("&quot;"))
			{
				Out += '"';
				S.remove_prefix(6);
			}
			else if(S.starts_with("&#039;"))
			{
				Out += '\'';
				S.remove_prefix(6);
			}
			else if(S.starts_with("&#39;"))
			{
				Out += '\'';
				S.remove_prefix(5);
			}
			else
			{
				Out += '&';
				S.remove_prefix(1);
			}
		}
		return str_utf8_check(Out.c_str()) ? Out : "";
	}
	// Parse only bounded cards. A damaged response must not replace the last valid snapshot.
	inline CatalogPtr ParseCatalog(std::string_view Html, int64_t Stamp)
	{
		if(Html.size() > 4 * 1024 * 1024 || Html.find('\0') != Html.npos)
			return {};
		constexpr std::string_view Marker = "<div class=\"card mb-4 box-shadow\">";
		auto Result = std::make_shared<CCatalog>();
		Result->m_Fetched = Stamp;
		while(true)
		{
			auto Pos = Html.find(Marker);
			if(Pos == Html.npos)
				break;
			Html.remove_prefix(Pos + Marker.size());
			auto Card = Html.substr(0, Html.find(Marker));
			auto Footer = Card.find("card-footer");
			if(Card.size() > 16384 || Footer == Card.npos || Card.find("</div>", Footer) == Card.npos)
				return {};
			auto Name = Plain(Take(Card, "<h4 class=\"my-0 font-weight-normal\">", "</h4>"));
			auto Row = [&]() { return Take(Card, "<li class=\"list-group-item\">", "</li>"); };
			auto Icons = Row();
			CMapInfo Info;
			int Total = 0;
			while(!Icons.empty())
			{
				auto Icon = Take(Icons, "class=\"bi bi-", "\"");
				if(Icon == "star-fill")
					Info.m_Stars++;
				else if(Icon != "star")
					break;
				Total++;
			}
			Info.m_Category = Plain(Row());
			auto Price = Row();
			Info.m_Author = Plain(Row());
			if(Name.empty() || Total != 5 || Info.m_Category.empty() || Info.m_Category.size() > 48 || !Price.ends_with(" points"))
				return {};
			Price.remove_suffix(7);
			auto End = Price.data() + Price.size();
			auto N = std::from_chars(Price.data(), End, Info.m_Cost);
			if(N.ec != std::errc() || N.ptr != End || Info.m_Cost < 0 || !Result->m_Maps.emplace(Name, std::move(Info)).second)
				return {};
		}
		if(Result->m_Maps.empty())
			return {};
		return Result;
	}
	inline CatalogPtr ReadCatalog(IStorage *S)
	{
		auto File = S->OpenFile(CatalogFile, IOFLAG_READ, IStorage::TYPE_SAVE);
		if(!File)
			return {};
		int64_t Stamp = 0;
		unsigned Size = 0;
		bool Ok = io_read(File, &Stamp, sizeof(Stamp)) == sizeof(Stamp) && io_read(File, &Size, sizeof(Size)) == sizeof(Size) && Size > 0 && Size <= 4 * 1024 * 1024;
		std::string Body;
		if(Ok)
		{
			Body.resize(Size);
			Ok = io_read(File, Body.data(), Size) == Size;
		}
		io_close(File);
		return Ok ? ParseCatalog(Body, Stamp) : CatalogPtr{};
	}
	inline void CacheCatalog(IStorage *S, const std::string &Html, int64_t Stamp)
	{
		S->CreateFolder("finish-cards", IStorage::TYPE_SAVE);
		const char *Tmp = "finish-cards/kog-catalog-v1.tmp";
		auto File = S->OpenFile(Tmp, IOFLAG_WRITE, IStorage::TYPE_SAVE);
		if(!File)
			return;
		unsigned Size = unsigned(Html.size());
		bool Ok = io_write(File, &Stamp, sizeof(Stamp)) == sizeof(Stamp) && io_write(File, &Size, sizeof(Size)) == sizeof(Size) && io_write(File, Html.data(), Size) == Size;
		if(io_close(File) == 0 && Ok && S->RenameFile(Tmp, CatalogFile, IStorage::TYPE_SAVE))
			return;
		S->RemoveFile(Tmp, IStorage::TYPE_SAVE);
	}
}
#endif
