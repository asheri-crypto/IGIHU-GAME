// IGIHU - The Fog. A 2D cinematic fighting game set in Rwanda.
#include "Game.hpp"
#include <filesystem>
#include <iostream>

int main(int argc, char** argv) {
  // run from the executable's folder so assets/ is always found
  std::error_code ec;
  auto exe = std::filesystem::canonical("/proc/self/exe", ec);
  if (ec && argc > 0) exe = std::filesystem::absolute(argv[0]);
  if (!exe.empty() && std::filesystem::exists(exe.parent_path() / "assets")) std::filesystem::current_path(exe.parent_path());
  try {
    ig::Game game;
    game.run();
  } catch (const std::exception& e) {
    std::cerr << "IGIHU error: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
