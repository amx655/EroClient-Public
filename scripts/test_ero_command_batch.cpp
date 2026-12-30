#include <engine/client/graphics_threaded.h>

#include <cassert>

int main()
{
	using CRender = CCommandBuffer::SCommand_Render;
	CCommandBuffer Buffer(4096, 4096);
	CCommandBuffer::SVertex aVertices[16]{};
	CRender First;
	First.m_State = {};
	First.m_pVertices = aVertices;
	First.m_PrimCount = 1;
	First.m_PrimType = EPrimitiveType::QUADS;
	assert(Buffer.AddCommandUnsafe(First));
	CRender Second = First;
	Second.m_pVertices += 4;
	auto Reject = [&](CRender Next) {
		assert(!Buffer.MergeAdjacent(Next, 4));
		assert(static_cast<CRender *>(Buffer.Head())->m_PrimCount == 1);
	};
	auto Changed = Second;
	Changed.m_State.m_Texture++;
	Reject(Changed);
	Changed = Second;
	Changed.m_State.m_ClipEnable = true;
	Reject(Changed);
	Changed = Second;
	Changed.m_State.m_Clarity.w = 1;
	Reject(Changed);
	Changed = Second;
	Changed.m_State.m_BlendMode = EBlendMode::ADDITIVE;
	Reject(Changed);
	Changed = Second;
	Changed.m_State.m_WrapMode = EWrapMode::CLAMP;
	Reject(Changed);
	Changed = Second;
	Changed.m_State.m_ScreenBR.x++;
	Reject(Changed);
	Changed = Second;
	Changed.m_pVertices++;
	Reject(Changed);
	Changed = Second;
	Changed.m_PrimType = EPrimitiveType::LINES;
	Reject(Changed);
	assert(!Buffer.MergeAdjacent(Second, 3));
	assert(Buffer.MergeAdjacent(Second, 4));
	assert(Buffer.m_CommandCount == 1 && static_cast<CRender *>(Buffer.Head())->m_PrimCount == 2);
	Second.m_pVertices += 4;
	assert(Buffer.AddCommandUnsafe(CCommandBuffer::SCommand_Clear{}));
	assert(!Buffer.MergeAdjacent(Second, 4));
	Buffer.Reset();
	assert(!Buffer.MergeAdjacent(First, 4));
	static CCommandBuffer::SVertex s_aLarge[CCommandBuffer::MAX_VERTICES + 4]{};
	First.m_pVertices = s_aLarge;
	First.m_PrimCount = CCommandBuffer::MAX_VERTICES / 4 - 1;
	assert(Buffer.AddCommandUnsafe(First));
	Second.m_pVertices = s_aLarge + CCommandBuffer::MAX_VERTICES - 4;
	assert(Buffer.MergeAdjacent(Second, 4));
	Second.m_pVertices += 4;
	assert(!Buffer.MergeAdjacent(Second, 4));
}
