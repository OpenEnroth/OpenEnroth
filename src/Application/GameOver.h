#pragma once

#include <memory>

class GraphicsImage;

/**
 * @offset 0x4BF91E (part of `GameOver_Loop`)
 */
void GameOver_Setup();

/**
 * @offset 0x4BF91E (part of `GameOver_Loop`)
 */
std::unique_ptr<GraphicsImage> CreateWinnerCertificate();
