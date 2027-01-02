#pragma once

#include <memory>

class GraphicsImage;

/**
 * @offset 0x4BF91E
 */
void GameOver_Setup();
std::unique_ptr<GraphicsImage> CreateWinnerCertificate();
