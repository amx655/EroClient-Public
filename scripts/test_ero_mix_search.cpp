#include <game/client/components/ero_mix_search.h>
#include <cassert>

int main()
{
	using namespace EroMixSearch;
	assert(Form("САКУРА", LATIN) == "sakura");
	assert(Form("ыфлгкф", SWAPPED) == "sakura");
	assert(Form("cfr ehf", SWAPPED) == "сак ура");
	assert(CQuery("Сакура").Score("sakura", "") >= 0);
	assert(CQuery("ыфлгкф").Score("sakura", "") >= 0);
	assert(CQuery("cfrehf").Score("сакура", "") >= 0);
	assert(CQuery("sakrua").Score("sakura", "") >= 0);
	assert(CQuery("розовый").Score("pink", "розовый") >= 0);
	assert(CQuery("smkoe").Score("confetti", "дым smoke") < 0);
	assert(CQuery("smke").Score("confetti", "дым smoke") >= 0);
	assert(CQuery("unrelated").Score("sakura", "pink rose") < 0);
	CQuery Query("Sakura");
	assert(Query.Score("sakura", "") == 0);
	assert(Query.Score("sakura", "") < Query.Score("sakura dawn", ""));
	assert(Query.Score("sakura dawn", "") < Query.Score("red sakura", ""));
}
