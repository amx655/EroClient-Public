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

 };
 inline CUIRect Draw(ITextRender *Text, const CUIRect &Area, int Index, const char *Value)
 {
  const auto &W = Items[Index];
  const auto Theme = EroThemes::Current();
  const float Unit = Area.h / 300.f;
  float Size = 8 * Unit * W.Scale / 100.f;
  const float Width = Text->TextWidth(Size, Value);
  Size *= std::min(1.f, (Area.w - 8 * Unit) / std::max(.01f, Width));
  CUIRect Box{Area.x, Area.y, std::min(Area.w, Width + 8 * Unit), Size + 4 * Unit};
  Box.x += (Area.w - Box.w) * W.X / 100.f;
  Box.y += (Area.h - Box.h) * W.Y / 100.f;
  const float Alpha = W.Opacity / 100.f;
  const ColorRGBA Colors[] = {Theme.m_Text, Theme.m_Accent, ColorRGBA(1,1,1), ColorRGBA(.45f,1,.72f), ColorRGBA(1,.78f,.32f), ColorRGBA(.5f,.82f,1)};
  if(W.Style)
   Box.Draw(Theme.m_Back.WithAlpha(.75f * Alpha), IGraphics::CORNER_ALL, W.Style == 1 ? Unit * 3 : 0);
  if(W.Style == 2)
   CUIRect{Box.x, Box.y, Unit, Box.h}.Draw(Theme.m_Accent.WithAlpha(Alpha),0,0);
  const auto Old = Text->GetTextColor();
  const auto Outline = Text->GetTextOutlineColor();
  Text->TextColor(Colors[W.Color].WithAlpha(Alpha));
  Text->TextOutlineColor(Outline.WithAlpha(Outline.a * Alpha));
  Text->Text(Box.x + 4 * Unit, Box.y + 2 * Unit, Size, Value);
  Text->TextColor(Old);
  Text->TextOutlineColor(Outline);
  return Box;
 }
}
#endif
