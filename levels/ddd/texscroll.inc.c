void scroll_gfx_mat_ddd_dl_creekstream_layer1_area1() {
	Gfx *mat = segmented_to_virtual(mat_ddd_dl_creekstream_layer1_area1);


	shift_s(mat, 13, PACK_TILESIZE(0, 2));
	shift_t(mat, 13, PACK_TILESIZE(0, 1));
	shift_s(mat, 18, PACK_TILESIZE(0, 1));

};

void scroll_gfx_mat_ddd_dl_creek_stream_layer6() {
	Gfx *mat = segmented_to_virtual(mat_ddd_dl_creek_stream_layer6);

	shift_t(mat, 17, PACK_TILESIZE(0, 3));

};

void scroll_gfx_mat_ddd_dl_cavewater_001_layer6_area1() {
	Gfx *mat = segmented_to_virtual(mat_ddd_dl_cavewater_001_layer6_area1);


	shift_t(mat, 14, PACK_TILESIZE(0, 1));
	shift_s(mat, 19, PACK_TILESIZE(0, 1));

};

void scroll_gfx_mat_ddd_dl_housewater_layer6_area2() {
	Gfx *mat = segmented_to_virtual(mat_ddd_dl_housewater_layer6_area2);


	shift_t(mat, 12, PACK_TILESIZE(0, 1));
	shift_s(mat, 17, PACK_TILESIZE(0, 1));

};

void scroll_gfx_mat_ddd_dl_f3dlite_material_049() {
	Gfx *mat = segmented_to_virtual(mat_ddd_dl_f3dlite_material_049);

	shift_s(mat, 9, PACK_TILESIZE(0, 1));
	shift_t_down(mat, 9, PACK_TILESIZE(0, 2));

};

void scroll_ddd() {
	scroll_gfx_mat_ddd_dl_creekstream_layer1_area1();
	scroll_gfx_mat_ddd_dl_creek_stream_layer6();
	scroll_gfx_mat_ddd_dl_cavewater_001_layer6_area1();
	scroll_gfx_mat_ddd_dl_housewater_layer6_area2();
	scroll_gfx_mat_ddd_dl_f3dlite_material_049();
};
