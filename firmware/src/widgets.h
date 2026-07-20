#pragma once
#include <vector>
#include "layout.h"
#include "model.h"
// nowEpoch para countdowns/"hace X"; lastEpoch = epoch del último snapshot.
void renderWidgets(const std::vector<Widget>& ws, const ClaudeData& d, long nowEpoch, long lastEpoch);

void drawImageWidget(const Widget& w, const char* path);   // .jpg desde LittleFS
void gifTick();                                            // avanza el frame del gif activo (llamar en loop())
void registerGif(const Widget& w, const char* path);       // activa un gif de LittleFS en la posición del widget
void clearGifs();                                          // desactiva el gif (antes de re-render)
