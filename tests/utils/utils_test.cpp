// Reduced motion, velocity tracking, SVG path import and text scramble.
#include "im_anim.h"
#include "imgui_internal.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

static int g_fail = 0;
#define CHECK(cond, ...) do { if (!(cond)) { g_fail++; printf("FAIL %d: ", __LINE__); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

static void begin_frame() { ImGui::NewFrame(); iam_update_begin_frame(); }
static void end_frame() { ImGui::Render(); }
static bool near(float a, float b, float eps) { return fabsf(a - b) <= eps; }

int main() {
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	io.DisplaySize = ImVec2(800, 600); io.DeltaTime = 1.0f / 60.0f; io.IniFilename = nullptr;
	io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
	float const dt = io.DeltaTime;
	iam_ease_desc lin = iam_ease_preset(iam_ease_linear);

	// ---------------- Reduced motion ----------------
	iam_set_reduced_motion(true, 0.0f);
	CHECK(iam_get_reduced_motion(), "reduced motion on");
	begin_frame();
	iam_tween_float(1, 1, 0.0f, 1.0f, lin, iam_policy_crossfade, dt);
	end_frame();
	begin_frame();
	float tw = iam_tween_float(1, 1, 50.0f, 1.0f, lin, iam_policy_crossfade, dt);
	float sp = iam_spring_float(1, 2, 80.0f, iam_spring_default(), dt);
	float pt = -1; iam_presence(1, true, &pt, dt);
	float osc = iam_oscillate(1, 10.0f, 1.0f, iam_wave_sine, 0.25f, dt);
	end_frame();
	CHECK(tw == 50.0f, "tween completes instantly (%.2f)", tw);
	CHECK(sp == 80.0f, "spring jumps to target (%.2f)", sp);
	CHECK(pt == 1.0f, "presence shows instantly (%.2f)", pt);
	CHECK(osc == 0.0f, "oscillation stilled with procedural_scale 0 (%.3f)", osc);
	iam_set_reduced_motion(false);

	// procedural_scale 0.5 applies exactly once (also through nested color -> vec4 calls)
	float o1 = 0, o2 = 0; ImVec4 c1, c2;
	ImVec4 const base(0.5f, 0.5f, 0.5f, 1.0f), amp(0.2f, 0.2f, 0.2f, 0.0f);
	for (int f = 0; f < 10; f++) {
		begin_frame();
		o1 = iam_oscillate(10, 10.0f, 1.0f, iam_wave_sine, 0.1f, dt);
		c1 = iam_oscillate_color(11, base, amp, 1.0f, iam_wave_sine, 0.1f, iam_col_srgb, dt);
		iam_set_reduced_motion(true, 0.5f);
		o2 = iam_oscillate(20, 10.0f, 1.0f, iam_wave_sine, 0.1f, dt);
		c2 = iam_oscillate_color(21, base, amp, 1.0f, iam_wave_sine, 0.1f, iam_col_srgb, dt);
		iam_set_reduced_motion(false);
		end_frame();
	}
	CHECK(fabsf(o1) > 1.0f && near(o2, o1 * 0.5f, 1e-3f), "procedural_scale 0.5 halves oscillation (%.3f vs %.3f)", o2, o1);
	CHECK(fabsf(c1.x - base.x) > 0.02f && near(c2.x - base.x, (c1.x - base.x) * 0.5f, 1e-3f), "nested color oscillation scaled once (%.4f vs %.4f)", c2.x - base.x, c1.x - base.x);

	// ---------------- Velocity tracking ----------------
	float v = 0, val = 0;
	for (int f = 0; f < 60; f++) { begin_frame(); val += 2.0f; v = iam_track_velocity_float(1, val, dt); end_frame(); }
	CHECK(near(v, 120.0f, 1.0f), "tracks 2 units/frame = 120/s (%.2f)", v);
	ImVec2 v2;
	for (int f = 0; f < 60; f++) { begin_frame(); v2 = IAM_VEC2_TO_IM(iam_track_velocity_vec2(2, iam_v2(f * 1.0f, -f * 3.0f), dt)); end_frame(); }
	CHECK(near(v2.x, 60.0f, 1.0f) && near(v2.y, -180.0f, 2.0f), "vec2 velocity (%.1f, %.1f)", v2.x, v2.y);

	// ---------------- SVG ----------------
	CHECK(iam_path_from_svg(1, "M0 0 L100 0") && near(iam_path_length(1), 100.0f, 0.5f), "M/L line length 100 (%.2f)", iam_path_length(1));
	CHECK(iam_path_from_svg(2, "M0,0 H100 V100 Z") && near(iam_path_length(2), 341.42f, 1.0f), "H/V/Z closed triangle (%.2f)", iam_path_length(2));
	CHECK(iam_path_from_svg(3, "m10 10 l10 0 0 10 h-10z") && near(iam_path_length(3), 40.0f, 0.5f), "relative + implicit lineto square (%.2f)", iam_path_length(3));
	CHECK(iam_path_from_svg(4, "M0 0 A50 50 0 0 1 100 0") && near(iam_path_length(4), 157.08f, 1.5f), "arc half circle length (%.2f)", iam_path_length(4));
	ImVec2 mid = IAM_VEC2_TO_IM(iam_path_evaluate_at_distance(4, iam_path_length(4) * 0.5f));
	CHECK(near(mid.x, 50.0f, 1.0f) && near(mid.y, -50.0f, 1.0f), "arc passes through (50,-50) (%.1f, %.1f)", mid.x, mid.y);
	CHECK(iam_path_from_svg(5, "M0 0 C0 50 100 50 100 0 S200 -50 200 0") && near(IAM_VEC2_TO_IM(iam_path_evaluate(5, 1.0f)).x, 200.0f, 0.01f), "cubic + smooth cubic end point");
	CHECK(iam_path_from_svg(6, "M0 0 Q50 100 100 0 T200 0") && near(IAM_VEC2_TO_IM(iam_path_evaluate(6, 1.0f)).x, 200.0f, 0.01f), "quadratic + smooth quadratic end point");
	CHECK(iam_path_from_svg(7, "M0 0 L10 0", 2.0f, iam_v2(5, 5)) && near(IAM_VEC2_TO_IM(iam_path_evaluate(7, 1.0f)).x, 25.0f, 0.01f) && near(IAM_VEC2_TO_IM(iam_path_evaluate(7, 1.0f)).y, 5.0f, 0.01f), "scale and offset");
	CHECK(iam_path_from_svg(8, "M1e1 0L-1.5-2.5.5.5"), "number formats: exponent, packed signs and dots");
	CHECK(!iam_path_from_svg(9, "L10 10") && !iam_path_exists(9), "rejects data without M (builds nothing)");
	CHECK(!iam_path_from_svg(9, "M0 0 L10") && !iam_path_exists(9), "rejects missing coordinate");
	CHECK(!iam_path_from_svg(9, "") && !iam_path_from_svg(9, "M0 0 X5 5"), "rejects empty / unknown command");

	// ---------------- Text scramble ----------------
	char buf[128];
	char const* text = "Hello World";
	iam_text_scramble(buf, sizeof(buf), text, 1.0f);
	CHECK(strcmp(buf, text) == 0, "progress 1 = final text");
	int n = iam_text_scramble(buf, sizeof(buf), text, 0.0f);
	CHECK(n == (int)strlen(text) && buf[5] == ' ' && strcmp(buf, text) != 0, "progress 0: same length, space kept, scrambled (%s)", buf);
	iam_text_scramble(buf, sizeof(buf), text, 0.5f);
	CHECK(strncmp(buf, "Hello", 5) == 0, "progress 0.5 reveals left half (%s)", buf);
	iam_text_scramble(buf, sizeof(buf), "h\xC3\xA9llo", 1.0f);
	CHECK(strcmp(buf, "h\xC3\xA9llo") == 0, "UTF-8 kept at progress 1");
	iam_text_scramble(buf, 4, text, 1.0f);
	CHECK(strlen(buf) == 3, "respects out_size");
	iam_text_scramble_opts ro; ro.random_order = true; ro.seed = 7;
	int revealed = 0;
	iam_text_scramble(buf, sizeof(buf), "abcdefghijklmnopqrstuvwxyz", 0.5f, ro);
	for (int i = 0; i < 26; i++) revealed += buf[i] == 'a' + i;
	CHECK(revealed >= 7 && revealed <= 20, "random order reveals about half (%d/26)", revealed);

	// ---------------- Text outlines as paths ----------------
	ImGui::NewFrame(); iam_update_begin_frame(); ImGui::Begin("tp");
	ImGuiID const TXT = ImHashStr("txt");
	int nc = iam_text_to_paths(TXT, "Hi", 40.0f, iam_v2(100, 50));
	float minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f;
	bool all_exist = nc > 0;
	for (int i = 0; i < nc; i++) {
		ImGuiID pid = iam_text_path_id(TXT, i);
		all_exist &= iam_path_exists(pid);
		for (int k = 0; k <= 10; k++) { ImVec2 q = IAM_VEC2_TO_IM(iam_path_evaluate(pid, k / 10.0f)); minx = ImMin(minx, q.x); maxx = ImMax(maxx, q.x); miny = ImMin(miny, q.y); maxy = ImMax(maxy, q.y); }
	}
	CHECK(nc >= 2 && all_exist, "\"Hi\" gives contours as paths (%d)", nc);
	CHECK(minx >= 100.0f && maxx < 160.0f && miny >= 50.0f && maxy <= 95.0f, "contours inside the text box (x %.1f..%.1f, y %.1f..%.1f)", minx, maxx, miny, maxy);
	int no = iam_text_to_paths(ImHashStr("o"), "O", 40.0f);
	CHECK(no >= 2, "\"O\" has an outer and an inner contour (%d)", no);
	int n2 = iam_text_to_paths(ImHashStr("two"), "I\nI", 40.0f);
	ImVec2 a0 = IAM_VEC2_TO_IM(iam_path_evaluate(iam_text_path_id(ImHashStr("two"), 0), 0.0f));
	ImVec2 a1 = IAM_VEC2_TO_IM(iam_path_evaluate(iam_text_path_id(ImHashStr("two"), n2 - 1), 0.0f));
	CHECK(n2 >= 2 && a1.y > a0.y + 30.0f, "'\n' starts a new line (%.1f -> %.1f)", a0.y, a1.y);
	ImDrawList* tdl = ImGui::GetWindowDrawList();
	int tv0 = tdl->VtxBuffer.Size;
	iam_text_paths_draw(tdl, TXT, nc, 0.5f, IM_COL32_WHITE, 2.0f);
	CHECK(tdl->VtxBuffer.Size > tv0, "iam_text_paths_draw draws");
	CHECK(iam_text_to_paths(ImHashStr("none"), "", 40.0f) == 0 && iam_text_to_paths(ImHashStr("none"), "x", 0.0f) == 0, "empty text / zero size: no paths");
	ImGui::End(); ImGui::Render();

	// ---------------- Style tween: reaches the target, then stays idle until the target changes ----------------
	{
		ImGuiStyle const original = ImGui::GetStyle();
		ImGuiStyle red = original; red.Colors[ImGuiCol_WindowBg] = ImVec4(1, 0, 0, 1); red.Alpha = 0.5f;
		ImGuiStyle blue = original; blue.Colors[ImGuiCol_WindowBg] = ImVec4(0, 0, 1, 1); blue.Alpha = 0.75f;
		iam_style_register(ImHashStr("st_red"), red);
		iam_style_register(ImHashStr("st_blue"), blue);
		for (int f = 0; f < 30; f++) { begin_frame(); iam_style_tween(77, ImHashStr("st_red"), 0.2f, lin, iam_col_oklab, dt); end_frame(); }
		ImVec4 const reached = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
		CHECK(near(reached.x, 1.0f, 1e-3f) && near(reached.z, 0.0f, 1e-3f) && near(ImGui::GetStyle().Alpha, 0.5f, 1e-4f), "style tween reaches its target (%.3f %.3f)", reached.x, reached.z);
		ImGui::GetStyle().Alpha = 0.9f;  // edited after the tween finished: an idle tween leaves it alone
		for (int f = 0; f < 5; f++) { begin_frame(); iam_style_tween(77, ImHashStr("st_red"), 0.2f, lin, iam_col_oklab, dt); end_frame(); }
		CHECK(ImGui::GetStyle().Alpha == 0.9f, "finished style tween stays idle (alpha %.3f)", ImGui::GetStyle().Alpha);
		begin_frame(); iam_style_tween(77, ImHashStr("st_blue"), 0.2f, lin, iam_col_oklab, dt); end_frame();
		float const mid = ImGui::GetStyle().Colors[ImGuiCol_WindowBg].z;
		for (int f = 0; f < 30; f++) { begin_frame(); iam_style_tween(77, ImHashStr("st_blue"), 0.2f, lin, iam_col_oklab, dt); end_frame(); }
		ImVec4 const now = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
		CHECK(mid > 0.0f && mid < 1.0f && near(now.z, 1.0f, 1e-3f) && near(ImGui::GetStyle().Alpha, 0.75f, 1e-4f), "new target starts a new tween (mid %.3f, end %.3f)", mid, now.z);
		// Blends match iam_get_blended_color in every space, also after a style is registered again
		bool blend_ok = true;
		for (int pass = 0; pass < 2; pass++) {
			if (pass == 1) { blue.Colors[ImGuiCol_WindowBg] = ImVec4(0, 1, 0, 0.5f); iam_style_register(ImHashStr("st_blue"), blue); }
			for (int sp = iam_col_srgb; sp <= iam_col_oklch; sp++) {
				ImGuiStyle out = original;
				iam_style_blend_to(ImHashStr("st_red"), ImHashStr("st_blue"), 0.3f, &out, sp);
				ImVec4 const e = IAM_VEC4_TO_IM(iam_get_blended_color(IAM_VEC4_FROM_IM(red.Colors[ImGuiCol_WindowBg]), IAM_VEC4_FROM_IM(blue.Colors[ImGuiCol_WindowBg]), 0.3f, sp));
				ImVec4 const v = out.Colors[ImGuiCol_WindowBg];
				if (!(near(v.x, e.x, 1e-6f) && near(v.y, e.y, 1e-6f) && near(v.z, e.z, 1e-6f) && near(v.w, e.w, 1e-6f))) blend_ok = false;
			}
		}
		CHECK(blend_ok, "style blends follow iam_get_blended_color, also after re-registering");
		ImGui::GetStyle() = original;
	}

	// ---------------- Every tween lands exactly on its target, under each policy ----------------
	{
		iam_path::begin(ImHashStr("land_path"), iam_v2(0, 0)).line_to(iam_v2(30, 0)).line_to(iam_v2(30, 40)).end();
		iam_ease_per_axis pa;
		char failed[512] = "";
		for (int pol = iam_policy_crossfade; pol <= iam_policy_queue; pol++) {
			ImGuiID const id = 7000 + (ImGuiID)pol * 100;
			for (int f = 0; f < 45; f++) {  // frame 0: first target; then the second target
				bool const second = f > 0;
				begin_frame();
				float const vf = iam_tween_float(id, 1, second ? 7.5f : 2.0f, 0.25f, lin, pol, dt);
				iam_vec2 const v2 = iam_tween_vec2(id, 2, second ? iam_v2(3, -4) : iam_v2(1, 1), 0.25f, lin, pol, dt);
				iam_vec4 const v4 = iam_tween_vec4(id, 3, second ? iam_v4(1, 2, 3, 4) : iam_v4(0, 0, 0, 0), 0.25f, lin, pol, dt);
				int const vi = iam_tween_int(id, 4, second ? 9 : 1, 0.25f, lin, pol, dt);
				iam_vec4 vc[5];
				for (int sp = iam_col_srgb; sp <= iam_col_oklch; sp++)
					vc[sp] = iam_tween_color(id, 10 + (ImGuiID)sp, second ? iam_v4(0.2f, 0.6f, 0.9f, 0.5f) : iam_v4(1, 0, 0, 1), 0.25f, lin, pol, sp, dt);
				iam_vec2 const p2 = iam_tween_vec2_per_axis(id, 20, second ? iam_v2(-5, 6) : iam_v2(0, 0), 0.25f, pa, pol, dt);
				iam_vec4 const p4 = iam_tween_vec4_per_axis(id, 21, second ? iam_v4(5, 6, 7, 8) : iam_v4(0, 0, 0, 0), 0.25f, pa, pol, dt);
				iam_vec4 const pc = iam_tween_color_per_axis(id, 22, second ? iam_v4(0.1f, 0.2f, 0.3f, 0.4f) : iam_v4(1, 1, 1, 1), 0.25f, pa, pol, iam_col_oklab, dt);
				iam_vec2 const pp = iam_tween_path(id, 23, ImHashStr("land_path"), 0.25f, lin, pol, dt);
				end_frame();
				if (f == 44) {
					auto fail = [&](char const* what) { size_t l = strlen(failed); snprintf(failed + l, sizeof(failed) - l, "%s/%d ", what, pol); };
					if (vf != 7.5f) fail("float");
					if (!(v2.x == 3 && v2.y == -4)) fail("vec2");
					if (!(v4.x == 1 && v4.y == 2 && v4.z == 3 && v4.w == 4)) fail("vec4");
					if (vi != 9) fail("int");
					for (int sp = iam_col_srgb; sp <= iam_col_oklch; sp++)
						if (!(near(vc[sp].x, 0.2f, 1e-5f) && near(vc[sp].y, 0.6f, 1e-5f) && near(vc[sp].z, 0.9f, 1e-5f) && vc[sp].w == 0.5f)) fail("color");
					if (!(p2.x == -5 && p2.y == 6)) fail("vec2_per_axis");
					if (!(p4.x == 5 && p4.y == 6 && p4.z == 7 && p4.w == 8)) fail("vec4_per_axis");
					if (!(near(pc.x, 0.1f, 1e-5f) && near(pc.y, 0.2f, 1e-5f) && near(pc.z, 0.3f, 1e-5f) && near(pc.w, 0.4f, 1e-5f))) fail("color_per_axis");
					if (!(near(pp.x, 30, 1e-4f) && near(pp.y, 40, 1e-4f))) fail("path");
				}
			}
		}
		CHECK(failed[0] == 0, "every tween type lands on its target (failed: %s)", failed);
	}

	// ---------------- Transform tween: rotation follows its mode, also after a retarget ----------------
	{
		float const two_pi = 6.2831853f;
		float const way[4] = { 1.0f, 1.0f - two_pi, 1.0f, 1.0f - two_pi };  // rotation travelled: shortest, longest, cw, ccw
		bool ok = true;
		for (int mode = iam_rotation_shortest; mode <= iam_rotation_ccw; mode++) {
			ImGuiID const id = 900 + (ImGuiID)mode;
			iam_transform target; target.rotation = 0.0f;
			begin_frame(); iam_tween_transform(id, 1, target, 0.25f, lin, iam_policy_crossfade, mode, dt); end_frame();
			target.rotation = 1.0f;
			float mid = 0.0f, last = 0.0f;
			for (int f = 0; f < 30; f++) {
				begin_frame();
				last = iam_tween_transform(id, 1, target, 0.25f, lin, iam_policy_crossfade, mode, dt).rotation;
				if (f == 5) mid = last;
				end_frame();
			}
			// Direction from the mode; landing snaps to the target value (same angle as the end of the path)
			if (!(mid != 0.0f && (mid > 0.0f) == (way[mode] > 0.0f) && last == 1.0f)) ok = false;
			if (mode == iam_rotation_shortest) {  // retarget: the new rotation difference is used
				target.rotation = 2.0f;
				for (int f = 0; f < 30; f++) { begin_frame(); last = iam_tween_transform(id, 1, target, 0.25f, lin, iam_policy_crossfade, mode, dt).rotation; end_frame(); }
				if (!near(last, 2.0f, 1e-4f)) ok = false;
			}
		}
		CHECK(ok, "transform tween rotates per mode (shortest / longest / cw / ccw) and lands, also after a retarget");
		// A finished gradient tween lands exactly on its target
		iam_gradient g0 = iam_gradient::two_color(iam_v4(1, 0, 0, 1), iam_v4(0, 0, 1, 1)), g1 = iam_gradient::two_color(iam_v4(0, 1, 0, 1), iam_v4(1, 1, 0, 0.5f));
		begin_frame(); iam_tween_gradient(950, 1, g0, 0.25f, lin, iam_policy_crossfade, iam_col_oklab, dt); end_frame();
		iam_gradient gl;
		for (int f = 0; f < 30; f++) { begin_frame(); gl = iam_tween_gradient(950, 1, g1, 0.25f, lin, iam_policy_crossfade, iam_col_oklab, dt); end_frame(); }
		bool landed = gl.colors.Size == 2;
		for (int i = 0; landed && i < 2; i++) landed = gl.colors[i].x == g1.colors[i].x && gl.colors[i].y == g1.colors[i].y && gl.colors[i].z == g1.colors[i].z && gl.colors[i].w == g1.colors[i].w;
		CHECK(landed, "gradient tween lands on its target");
	}

	// ---------------- Color tweens match iam_get_blended_color, after retarget and rebase ----------------
	{
		ImVec4 const red(1, 0, 0, 1), blue(0, 0, 1, 1), green(0, 1, 0, 0.5f);
		bool ok[5] = { true, true, true, true, true };
		for (int sp = iam_col_srgb; sp <= iam_col_oklch; sp++) {
			ImGuiID const id = 5000 + (ImGuiID)sp;
			ImVec4 from = red, to = blue;
			for (int f = 0; f < 40; f++) {
				begin_frame();
				if (f == 12) { from = IAM_VEC4_TO_IM(iam_tween_color(id, 1, IAM_VEC4_FROM_IM(to), 1.0f, lin, iam_policy_crossfade, sp, dt, IAM_VEC4_FROM_IM(red))); to = green; }  // retarget: restarts from here
				if (f == 25) {  // rebase: same target change through the other entry point
					from = IAM_VEC4_TO_IM(iam_tween_color(id, 1, IAM_VEC4_FROM_IM(to), 1.0f, lin, iam_policy_crossfade, sp, dt, IAM_VEC4_FROM_IM(red)));
					to = blue;
					iam_rebase_color(id, 1, IAM_VEC4_FROM_IM(to), dt);
				}
				ImVec4 const v = IAM_VEC4_TO_IM(iam_tween_color(id, 1, IAM_VEC4_FROM_IM(to), 1.0f, lin, iam_policy_crossfade, sp, dt, IAM_VEC4_FROM_IM(red)));
				ImVec4 const e = IAM_VEC4_TO_IM(iam_get_blended_color(IAM_VEC4_FROM_IM(from), IAM_VEC4_FROM_IM(to), iam_tween_progress(id, 1), sp));
				if (f > 0 && !(near(v.x, e.x, 1e-5f) && near(v.y, e.y, 1e-5f) && near(v.z, e.z, 1e-5f) && near(v.w, e.w, 1e-5f))) ok[sp] = false;
				end_frame();
			}
		}
		CHECK(ok[0] && ok[1] && ok[2] && ok[3] && ok[4], "color tweens follow iam_get_blended_color in every space (%d%d%d%d%d)", ok[0], ok[1], ok[2], ok[3], ok[4]);
	}

	// ---------------- iam_gc also collects oscillator and gradient tween states ----------------
	{
		// 8801 is used once then left idle; 8802 is used every frame
		float first = 0.0f, kept = 0.0f, later = 0.0f, gone = 0.0f;
		begin_frame(); first = iam_oscillate(8801, 1.0f, 0.7f, iam_wave_sine, 0.0f, dt); kept = iam_oscillate(8802, 1.0f, 0.7f, iam_wave_sine, 0.0f, dt); end_frame();
		for (int f = 0; f < 20; f++) { begin_frame(); later = iam_oscillate(8802, 1.0f, 0.7f, iam_wave_sine, 0.0f, dt); end_frame(); }
		iam_gc(5);
		begin_frame(); gone = iam_oscillate(8801, 1.0f, 0.7f, iam_wave_sine, 0.0f, dt); later = iam_oscillate(8802, 1.0f, 0.7f, iam_wave_sine, 0.0f, dt); end_frame();
		iam_gradient const g0 = iam_gradient::two_color(iam_v4(1, 0, 0, 1), iam_v4(0, 0, 1, 1)), g1 = iam_gradient::two_color(iam_v4(0, 1, 0, 1), iam_v4(0, 1, 0, 1));
		begin_frame(); iam_tween_gradient(8803, 1, g0, 1.0f, lin, iam_policy_crossfade, iam_col_srgb, dt); end_frame();
		for (int f = 0; f < 10; f++) { begin_frame(); end_frame(); }
		iam_gc(5);
		begin_frame(); iam_gradient const gn = iam_tween_gradient(8803, 1, g1, 1.0f, lin, iam_policy_crossfade, iam_col_srgb, dt); end_frame();
		CHECK(gone == first && later != kept && gn.colors[0].y > 0.9f,  // a new channel starts from white; the collected one had landed on red
		      "oscillator / gradient states idle past max_age are collected (restart %.4f = %.4f, live one at %.4f, gradient restarted %.3f %.3f)", gone, first, later, gn.colors[0].x, gn.colors[0].y);
	}

	// ---------------- Channel pool: growth, gc sweeps and key reuse ----------------
	{
		// A long-lived channel must keep its state while thousands of others come and go.
		begin_frame(); iam_tween_float(777, 9, 100.0f, 10.0f, lin, iam_policy_crossfade, dt, 0.0f); end_frame();
		bool values_ok = true, reset_ok = true;
		for (int round = 0; round < 3; round++) {
			ImGuiID const base = 100000u + (ImGuiID)round * 3000u;  // overlapping ranges reuse removed keys
			for (int f = 0; f < 2; f++) {
				begin_frame();
				for (int i = 0; i < 6000; i++) {
					float v = iam_tween_float(base + (ImGuiID)i, 9, 10.0f, 1.0f, lin, iam_policy_crossfade, dt, 0.0f);
					if (f == 1 && !(v > 0.0f && v < 10.0f)) values_ok = false;
				}
				iam_tween_float(777, 9, 100.0f, 10.0f, lin, iam_policy_crossfade, dt, 0.0f);
				end_frame();
			}
			for (int f = 0; f < 3; f++) { begin_frame(); iam_tween_float(777, 9, 100.0f, 10.0f, lin, iam_policy_crossfade, dt, 0.0f); end_frame(); }
			iam_gc(1);  // drops every channel of this round, keeps 777
			begin_frame();
			if (iam_tween_float(base, 9, 0.0f, 1.0f, lin, iam_policy_crossfade, dt, 0.0f) != 0.0f) reset_ok = false;  // removed: lazy init again
			end_frame();
		}
		begin_frame(); float kept = iam_tween_float(777, 9, 100.0f, 10.0f, lin, iam_policy_crossfade, dt, 0.0f); end_frame();
		CHECK(values_ok, "6000 channels per round animate independently");
		CHECK(reset_ok, "gc'd channels start over");
		CHECK(kept > 0.0f && kept < 100.0f, "long-lived channel survives growth and sweeps (%.4f)", kept);
	}

	ImGui::DestroyContext();
	printf("%s (%d failures)\n", g_fail ? "FAILED" : "ALL PASSED", g_fail);
	return g_fail ? 1 : 0;
}
