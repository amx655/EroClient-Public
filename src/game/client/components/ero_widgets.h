#ifndef GAME_CLIENT_COMPONENTS_ERO_WIDGETS_H
#define GAME_CLIENT_COMPONENTS_ERO_WIDGETS_H
#include "ero_themes.h"
#include <engine/textrender.h>

namespace EroWidgets
{
 inline double Mention = -10;
 inline int Selected = 0;
 inline char Highlight[192]{};
 inline double HighlightUntil = 0;
 struct CWidget
 {
  int &Enabled, &X, &Y, &Scale, &Opacity, &Color, &Style;
  int DefaultX, DefaultY;
  const char *Name, *Example;
 };
 inline CWidget Items[] = {
  {g_Config.m_EroWidgetFramesEnabled, g_Config.m_EroWidgetFramesX, g_Config.m_EroWidgetFramesY, g_Config.m_EroWidgetFramesScale, g_Config.m_EroWidgetFramesOpacity, g_Config.m_EroWidgetFramesColor, g_Config.m_EroWidgetFramesStyle, 97, 5, "FPS", "240 FPS"},
  {g_Config.m_EroWidgetPredictionEnabled, g_Config.m_EroWidgetPredictionX, g_Config.m_EroWidgetPredictionY, g_Config.m_EroWidgetPredictionScale, g_Config.m_EroWidgetPredictionOpacity, g_Config.m_EroWidgetPredictionColor, g_Config.m_EroWidgetPredictionStyle, 97, 12, "Prediction", "Pred 42 ms"},
  {g_Config.m_EroWidgetPingEnabled, g_Config.m_EroWidgetPingX, g_Config.m_EroWidgetPingY, g_Config.m_EroWidgetPingScale, g_Config.m_EroWidgetPingOpacity, g_Config.m_EroWidgetPingColor, g_Config.m_EroWidgetPingStyle, 97, 19, "Ping", "Ping 36 ms"},
  {g_Config.m_EroWidgetCoordsEnabled, g_Config.m_EroWidgetCoordsX, g_Config.m_EroWidgetCoordsY, g_Config.m_EroWidgetCoordsScale, g_Config.m_EroWidgetCoordsOpacity, g_Config.m_EroWidgetCoordsColor, g_Config.m_EroWidgetCoordsStyle, 97, 26, "Coordinates", "128.0 / 72.0"},
  {g_Config.m_EroWidgetClockEnabled, g_Config.m_EroWidgetClockX, g_Config.m_EroWidgetClockY, g_Config.m_EroWidgetClockScale, g_Config.m_EroWidgetClockOpacity, g_Config.m_EroWidgetClockColor, g_Config.m_EroWidgetClockStyle, 50, 3, "Timer", "01:24"},
  {g_Config.m_EroWidgetEstimateEnabled, g_Config.m_EroWidgetEstimateX, g_Config.m_EroWidgetEstimateY, g_Config.m_EroWidgetEstimateScale, g_Config.m_EroWidgetEstimateOpacity, g_Config.m_EroWidgetEstimateColor, g_Config.m_EroWidgetEstimateStyle, 50, 10, "Estimated finish", "~ 02:08.45"},

  {g_Config.m_EroPerfEnabled, g_Config.m_EroPerfX, g_Config.m_EroPerfY, g_Config.m_EroPerfScale, g_Config.m_EroPerfOpacity, g_Config.m_EroPerfColor, g_Config.m_EroPerfStyle, 98, 14, "Performance HUD", ""},
  {g_Config.m_EroTeamHud, g_Config.m_EroTeamX, g_Config.m_EroTeamY, g_Config.m_EroTeamScale, g_Config.m_EroTeamOpacity, g_Config.m_EroTeamColor, g_Config.m_EroTeamStyle, 2, 43, "Team HUD", ""},
 };
 // Keep previews out of the persistent configuration until Save.
 struct CLayout
 {
  int Enabled, X, Y, Scale, Opacity, Color, Style;
 };
 inline CLayout Draft[8];
 inline bool Editing = false, Snap = true;
 inline int Drag = -1;
 inline char Values[6][64]{};
 inline bool Enabled(int i) { return Editing ? Draft[i].Enabled : Items[i].Enabled; }
 inline void Begin(int Index = Selected)
 {
  Selected = Index;
  Drag = -1;
  Editing = true;
  for(int i = 0; i < 8; ++i)
  {
   const auto &W = Items[i];
   Draft[i] = {W.Enabled,W.X,W.Y,W.Scale,W.Opacity,W.Color,W.Style};
   if(i < 6)
    Values[i][0] = 0;
  }
 }
 inline void Finish(bool Save)
 {
  if(Save && Editing)
   for(int i = 0; i < 8; ++i)
   {
    auto &W = Items[i];
    const auto &D = Draft[i];
    W.Enabled = D.Enabled;
    W.X = D.X;
    W.Y = D.Y;
    W.Scale = D.Scale;
    W.Opacity = D.Opacity;
    W.Color = D.Color;
    W.Style = D.Style;
   }
  Editing = false;
  Drag = -1;
 }
 inline int Position(float Offset, float Span)
 {
  if(Span <= 0)
   return 0;
  if(Snap)
   for(int Anchor : {0,50,100})
    if(std::abs(Offset - Span * Anchor / 100.f) <= 7.f)
     return Anchor;
  return std::clamp(round_to_int(Offset * 100 / Span), 0, 100);
 }
 inline ColorRGBA Tint(int Index, ColorRGBA Default)
 {
  const ColorRGBA Colors[] = {Default, EroThemes::Current().m_Accent, ColorRGBA(1,1,1), ColorRGBA(.45f,1,.72f), ColorRGBA(1,.78f,.32f), ColorRGBA(.5f,.82f,1)};
  return Colors[Index];
 }
 inline CUIRect Draw(ITextRender *Text, const CUIRect &Area, int Index, const char *Value, bool Preview = false)
 {
  if(Editing && !Preview)
  {
   str_copy(Values[Index], Value);
   return {};
  }
  const auto &Item = Items[Index];
  const auto W = Preview ? Draft[Index] : CLayout{Item.Enabled,Item.X,Item.Y,Item.Scale,Item.Opacity,Item.Color,Item.Style};
  const auto Theme = EroThemes::Current();
  const float Unit = Area.h / 300.f;
  float Size = 8 * Unit * W.Scale / 100.f;
  const float Width = Text->TextWidth(Size, Value);
  Size *= std::min(1.f, (Area.w - 8 * Unit) / std::max(.01f, Width));
  CUIRect Box{Area.x, Area.y, std::min(Area.w, Width + 8 * Unit), Size + 4 * Unit};
  Box.x += (Area.w - Box.w) * W.X / 100.f;
  Box.y += (Area.h - Box.h) * W.Y / 100.f;
  const float Alpha = W.Opacity / 100.f;
  if(W.Style)
   Box.Draw(Theme.m_Back.WithAlpha(.75f * Alpha), IGraphics::CORNER_ALL, W.Style == 1 ? Unit * 3 : 0);
  if(W.Style == 2)
   CUIRect{Box.x, Box.y, Unit, Box.h}.Draw(Theme.m_Accent.WithAlpha(Alpha),0,0);
  const auto Old = Text->GetTextColor();
  const auto Outline = Text->GetTextOutlineColor();
  Text->TextColor(Tint(W.Color, Theme.m_Text).WithAlpha(Alpha));
  Text->TextOutlineColor(Outline.WithAlpha(Outline.a * Alpha));
  Text->Text(Box.x + 4 * Unit, Box.y + 2 * Unit, Size, Value);
  Text->TextColor(Old);
  Text->TextOutlineColor(Outline);
  return Box;
 }
}
#endif
