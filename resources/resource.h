// SPDX-License-Identifier: MIT
// AnimalPop embedded resource identifiers (shared by app.rc and the C++ app).
#pragma once

#define IDI_APP 201

// 8 animal avatars (320x320 RGBA PNG), in species-unlock order.
#define IDR_AVATAR_PANDA  401
#define IDR_AVATAR_PUP    402
#define IDR_AVATAR_CAT    403
#define IDR_AVATAR_RABBIT 404
#define IDR_AVATAR_PIG    405
#define IDR_AVATAR_BEAR   406
#define IDR_AVATAR_CUB    407
#define IDR_AVATAR_TIGER  408

// Audio (44.1 kHz / 16-bit PCM WAV).
#define IDR_BGM           500
#define IDR_SFX_CLICK     501
#define IDR_SFX_SELECT    502
#define IDR_SFX_SWAP      503
#define IDR_SFX_INVALID   504
#define IDR_SFX_MATCH1    505
#define IDR_SFX_MATCH2    506
#define IDR_SFX_MATCH3    507
#define IDR_SFX_MATCH4    508
#define IDR_SFX_SPECIAL   509
#define IDR_SFX_ROCKET    510
#define IDR_SFX_BOMB      511
#define IDR_SFX_RAINBOW   512
#define IDR_SFX_LIGHTNING 513
#define IDR_SFX_CRATE     514
#define IDR_SFX_COMBO     515
#define IDR_SFX_SHUFFLE   516
#define IDR_SFX_STAR      517
#define IDR_SFX_WIN       518
#define IDR_SFX_LOSE      519

// FX sprites (CC0): Kenney particle pack silhouettes + OpenGameArt explosion
// atlas (derived from Kenney smoke particles). Embedded as RCDATA PNG.
#define IDR_FX_FLARE      601
#define IDR_FX_SPARKLE    602
#define IDR_FX_SWIRL      603
#define IDR_FX_BOOM       604
