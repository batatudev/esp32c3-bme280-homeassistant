#pragma once

// Helper macro to select English or Polish string at runtime
#define TR(en, pl) (cfg.langPl ? (pl) : (en))