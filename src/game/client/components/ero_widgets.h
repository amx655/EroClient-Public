#ifndef GAME_CLIENT_COMPONENTS_ERO_WIDGETS_H
#define GAME_CLIENT_COMPONENTS_ERO_WIDGETS_H
#include "ero_themes.h"
#include "ero_chat_layout.h"
#include <engine/textrender.h>

namespace EroWidgets
{
 inline double Mention = -10;
 inline char Sender[64]{};
 inline bool AcceptMention(double Now)
 {
  if(Now - Mention < 3.0)
   return false;
  Mention = Now;
  return true;
 }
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
  {g_Config.m_EroWidgetProgressEnabled, g_Config.m_EroWidgetProgressX, g_Config.m_EroWidgetProgressY, g_Config.m_EroWidgetProgressScale, g_Config.m_EroWidgetProgressOpacity, g_Config.m_EroWidgetProgressColor, g_Config.m_EroWidgetProgressStyle, 50, 17, "Map progress", "~ 48%"},
  {g_Config.m_EroWidgetSpeedEnabled, g_Config.m_EroWidgetSpeedX, g_Config.m_EroWidgetSpeedY, g_Config.m_EroWidgetSpeedScale, g_Config.m_EroWidgetSpeedOpacity, g_Config.m_EroWidgetSpeedColor, g_Config.m_EroWidgetSpeedStyle, 97, 33, "Speed", "18.2 / 3.1"},
  {g_Config.m_EroWidgetAngleEnabled, g_Config.m_EroWidgetAngleX, g_Config.m_EroWidgetAngleY, g_Config.m_EroWidgetAngleScale, g_Config.m_EroWidgetAngleOpacity, g_Config.m_EroWidgetAngleColor, g_Config.m_EroWidgetAngleStyle, 97, 40, "Aim angle", "90°"},
  {g_Config.m_EroWidgetDummyEnabled, g_Config.m_EroWidgetDummyX, g_Config.m_EroWidgetDummyY, g_Config.m_EroWidgetDummyScale, g_Config.m_EroWidgetDummyOpacity, g_Config.m_EroWidgetDummyColor, g_Config.m_EroWidgetDummyStyle, 97, 47, "Dummy position", "128 / 72"},
  {g_Config.m_EroWidgetLocalEnabled, g_Config.m_EroWidgetLocalX, g_Config.m_EroWidgetLocalY, g_Config.m_EroWidgetLocalScale, g_Config.m_EroWidgetLocalOpacity, g_Config.m_EroWidgetLocalColor, g_Config.m_EroWidgetLocalStyle, 97, 54, "Local time", "12:34"},
  {g_Config.m_EroChat, g_Config.m_EroChatX, g_Config.m_EroChatY, g_Config.m_EroChatFont, g_Config.m_EroWidgetChatOpacity, g_Config.m_EroWidgetChatColor, g_Config.m_EroWidgetChatStyle, 0, 28, "Ero Chat", "Ero Chat"},
  {g_Config.m_EroWidgetDummySpeedEnabled, g_Config.m_EroWidgetDummySpeedX, g_Config.m_EroWidgetDummySpeedY, g_Config.m_EroWidgetDummySpeedScale, g_Config.m_EroWidgetDummySpeedOpacity, g_Config.m_EroWidgetDummySpeedColor, g_Config.m_EroWidgetDummySpeedStyle, 97, 61, "Dummy speed", "12 / 8"},
  {g_Config.m_EroWidgetDummyAngleEnabled, g_Config.m_EroWidgetDummyAngleX, g_Config.m_EroWidgetDummyAngleY, g_Config.m_EroWidgetDummyAngleScale, g_Config.m_EroWidgetDummyAngleOpacity, g_Config.m_EroWidgetDummyAngleColor, g_Config.m_EroWidgetDummyAngleStyle, 97, 68, "Dummy angle", "90°"},
 };
 inline constexpr int Count = sizeof(Items) / sizeof(Items[0]);
 inline bool PanelWidget(int i) { return i == 6 || i == 7; }
 // Keep previews out of the persistent configuration until Save.
 struct CLayout
 {
  int Enabled, X, Y, Scale, Opacity, Color, Style;
 };
 inline CLayout Draft[Count];
 inline bool Editing = false, Snap = true;
 inline int Drag = -1, Locks = 0;
 inline bool Locked(int Index) { return (Locks & (1 << Index)) != 0; }
 inline char Values[Count][64]{};
 inline bool Enabled(int i) { return Editing ? Draft[i].Enabled : Items[i].Enabled; }
 inline void Begin(int Index = Selected)
 {
  EroChat::Preview.Load();
  EroChat::Advanced = false;
  Locks = g_Config.m_EroHudLocks;
  Selected = Index;
  Drag = -1;
  Editing = true;
  for(int i = 0; i < Count; ++i)
  {
   const auto &W = Items[i];
   Draft[i] = {W.Enabled,W.X,W.Y,W.Scale,W.Opacity,W.Color,W.Style};
   if(!PanelWidget(i))
    Values[i][0] = 0;
  }
 }
 inline void Finish(bool Save)
 {
  if(Save && Editing)
   for(int i = 0; i < Count; ++i)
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
  if(Save && Editing)
  {
   g_Config.m_EroHudLocks = Locks;
   EroChat::Preview.Save();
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
