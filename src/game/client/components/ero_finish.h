#ifndef GAME_CLIENT_COMPONENTS_ERO_FINISH_H
#define GAME_CLIENT_COMPONENTS_ERO_FINISH_H
#include "ero_kog_catalog.h"
#include <engine/shared/config.h>
#include <game/localization.h>
#include <engine/graphics.h>
#include <engine/engine.h>
#include <engine/storage.h>
#include <deque>
#include <atomic>
#include <string>
#include <vector>
namespace EroFinish
{
	struct CResult
	{
		char m_Map[128]{}, m_Name[64]{}, m_Skin[64]{};
		int m_Time = 0, m_Kind = 0, m_Stars = -1, m_Points = -1;
		bool m_Fav = false;
		std::string m_Id, m_Date, m_Category;
		CMapInfo m_ExportMap;
		int m_Body = -1, m_Feet = -1;
		const char *Label() const { return m_Kind == 1 ? "First finish" : m_Kind == 2 ? "Personal best" :
												"Finish"; }
		int Accent() const
		{
			return m_Category == "Easy" ? 0x69dfbb : m_Category == "Main" ? 0xff98bd :
				m_Category == "Hard" ? 0xff916f : m_Category == "Insane" ? 0xc5a0ff :
				m_Category == "Extreme" ? 0xff647f : m_Category == "Mod" ? 0x85ceff : 0xe4adc9;
		}
		std::string Points() const
		{
			if(m_Points >= 0)
				return "+" + std::to_string(m_Points) + " PTS";
			return m_ExportMap.m_Category.empty() ? "" : "Points: " + std::to_string(m_ExportMap.m_Cost);
		}
		std::string Clock() const
		{
			char a[48];
			str_format(a, sizeof(a), "%02d:%02d:%02d.%03d", m_Time / 3600000, m_Time / 60000 % 60, m_Time / 1000 % 60, m_Time % 1000);
			return a;
		}
		std::string Title() const
		{
			std::string s = Clock();
			if(!m_Category.empty())
				s += "   " + m_Category;
			if(m_Stars > 0)
				s += "   " + std::to_string(m_Stars) + " ★";
			if(m_Points >= 0)
				s += "   +" + std::to_string(m_Points) + " pts";
			return s;
		}
	};
	struct CSync final : public IJob
	{
		std::atomic<bool> m_Stop{false};
		std::atomic<int> m_Progress{0};
		std::string m_Link, m_Detail, m_Error = "KoG unavailable";
		IStorage *m_S = nullptr;
		CatalogPtr m_Catalog;
		std::vector<CResult> m_Items;
		int m_Skipped = 0, m_Missing = 0;
		void Run() override;
	};
	inline std::shared_ptr<CSync> Import;
	inline bool Saving = false;
	inline int Index = 0, Saved = 0, Errors = 0;
	enum EOp
	{
		SCAN,
		REFRESH,
		WRITE,
		COPY,
		REMOVE,
		STAR
	};
	struct CTask final : public IJob
	{
		IStorage *m_S = nullptr;
		EOp m_Op = SCAN;
		CResult m_Card;
		CatalogPtr m_Catalog;
		std::vector<CResult> m_Items;
		std::deque<CResult> m_Refresh;
		CImageInfo m_Image;
		bool m_Ok = false;
		void Run() override;
	};
	inline CResult Current;
	inline int64_t Start = 0;
	inline std::string RatedMap, RatedServer, Status;
	inline int Stars = -1;
	inline std::vector<CResult> Items;
	inline std::deque<std::shared_ptr<CTask>> Queue;
	inline std::shared_ptr<CTask> Worker;
	inline std::deque<CResult> Refresh;
	inline bool Scanned = false;
	inline unsigned Revision = 0;
	inline bool Push(EOp Op, const CResult &Card = {})
	{
		if(Queue.size() >= 12)
		{
			Status = "Queue full";
			return false;
		}
		auto J = std::make_shared<CTask>();
		J->m_Op = Op;
		J->m_Card = Card;
		Queue.push_back(J);
		return true;
	}
	void Pump(IEngine *E, IStorage *S);
	void Finish(int Time, bool Record, int Diff, const char *Name, const char *Skin, int Body, int Feet);
}
#endif
