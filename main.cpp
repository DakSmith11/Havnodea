#include <iostream>

#include "Audio/audio.h"
#include "Backend/backend.h"
#include "Control/control.h"
#include "UI/ui.h"
#include "Visual/visual.h"

int main()
{
    std::cout << "Starting Havnodea..." << std::endl;

    audioHello();
    backendHello();
    controlHello();
    uiHello();
    visualHello();

    std::cout << "All modules connected successfully!" << std::endl;

    return 0;
}