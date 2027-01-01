#pragma once
#include "model/Model.h"

namespace wakesim::ui {

// per frame: beginui, drawpanel, drawchrome, endui
void beginUi();
void drawPanel(Model& m);
// cancels a drawing when another control is clicked
void endUi(Model& m);

// animated left edge
float panelLeft();

}
