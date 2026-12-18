
enum HackMapBufferWords {
    HMAP_HEADER_1          = 0,  // "TPW AP BUFFER   ", written by archipelago_init
    HMAP_HEADER_2          = 1,
    HMAP_HEADER_3          = 2,
    HMAP_HEADER_4          = 3,
    HMAP_FOUND_CLIENT      = 4,  // client -> game: 1 once the client has found the buffer
    HMAP_CONNECTED         = 5,  // client -> game: 1 once the server accepted the slot

    HMAP_MARIO_LEVEL_DATA = 6,
    HMAP_REPORTED_WARP = 7,
    HMAP_REPORTED_WARP_VERIFICATION = 8,
    HMAP_MARIO_PREVIOUS_LEVEL_DATA = 9,
    HMAP_LEVEL_NAME_1 = 10,
    HMAP_LEVEL_NAME_2 = 11,
    HMAP_LEVEL_NAME_3 = 12,
    

    HMAP_END,
};