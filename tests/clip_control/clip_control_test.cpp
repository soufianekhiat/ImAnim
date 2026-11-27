// Clip playhead control: reverse(), tween_to(), labels, iam_dir_reverse start, save/load of labels.
#include "im_anim.h"
#include "imgui_internal.h"
#include <stdio.h>
#include <math.h>

static int g_fail = 0;
#define CHECK(cond, ...) do { if (!(cond)) { g_fail++; printf("FAIL %d: ", __LINE__); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

static void frames(int n) {
	for (int i = 0; i < n; i++) { ImGui::NewFrame(); iam_update_begin_frame(); iam_clip_update(ImGui::GetIO().DeltaTime); ImGui::Render(); }
}
static float value(iam_instance inst) { float v = -1; inst.get_float(1, &v); return v; }
static bool near(float a, float b, float eps) { return fabsf(a - b) <= eps; }
static int g_marker_hits = 0;
static void on_marker(ImGuiID, ImGuiID, float, void*) { g_marker_hits++; }

int main() {
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	io.DisplaySize = ImVec2(800, 600); io.DeltaTime = 1.0f / 60.0f; io.IniFilename = nullptr;
	io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;

	ImGuiID const LIN = ImHashStr("lin"), REV = ImHashStr("rev"), LOOP = ImHashStr("loop"), LAB = ImHashStr("lab");
	iam_clip::begin(LIN).key_float(1, 0.0f, 0.0f).key_float(1, 1.0f, 1.0f).marker(0.4f, 7, on_marker).label(ImHashStr("mid"), 0.5f).end();
	iam_clip::begin(REV).key_float(1, 0.0f, 0.0f).key_float(1, 1.0f, 1.0f).set_loop(false, iam_dir_reverse, 0).end();
	iam_clip::begin(LOOP).key_float(1, 0.0f, 0.0f).key_float(1, 1.0f, 1.0f).set_loop(true, iam_dir_normal, -1).end();
	iam_clip::begin(LAB)
		.seq_begin()
			.key_float(1, 0.0f, 0.0f).key_float(1, 1.0f, 1.0f)
		.seq_end()
		.seq_begin()
			.label(ImHashStr("second"), 0.25f)
			.key_float(1, 0.5f, 2.0f)
		.seq_end()
		.end();

	// --- reverse() mid-play
	iam_instance a = iam_play(LIN, ImHashStr("a"));
	frames(30);
	CHECK(near(a.time(), 0.5f, 0.02f), "plays forward to 0.5 (%.3f)", a.time());
	a.reverse();
	CHECK(a.is_reversed(), "is_reversed after reverse()");
	frames(15);
	CHECK(near(a.time(), 0.25f, 0.02f) && near(value(a), 0.25f, 0.02f), "plays backward (%.3f)", a.time());
	frames(30);
	CHECK(!a.is_playing() && a.time() == 0.0f && value(a) == 0.0f, "finishes at the start when reversed");

	// --- reverse() on a finished instance plays it back
	iam_instance b = iam_play(LIN, ImHashStr("b"));
	frames(70);
	CHECK(!b.is_playing() && b.time() == 1.0f, "finished forward");
	b.reverse();
	frames(30);
	CHECK(b.is_playing() && near(b.time(), 0.5f, 0.02f), "finished instance plays back after reverse (%.3f)", b.time());

	// --- iam_dir_reverse starts at the end (non-looping reverse clips used to finish immediately)
	iam_instance r = iam_play(REV, ImHashStr("r"));
	CHECK(value(r) == 1.0f && r.time() == 1.0f, "reverse clip starts at the end (t=%.3f v=%.3f)", r.time(), value(r));
	frames(30);
	CHECK(r.is_playing() && near(value(r), 0.5f, 0.02f), "reverse clip plays back (%.3f)", value(r));
	frames(40);
	CHECK(!r.is_playing() && value(r) == 0.0f, "reverse clip finishes at 0");

	// --- normal looping unchanged
	iam_instance l = iam_play(LOOP, ImHashStr("l"));
	frames(90);
	CHECK(l.is_playing() && near(l.time(), 0.5f, 0.02f), "normal loop wraps (%.3f)", l.time());

	// --- tween_to: eases the playhead and holds; fires markers it crosses once
	iam_instance c = iam_play(LIN, ImHashStr("c"));
	c.pause();
	g_marker_hits = 0;
	c.tween_to(0.8f, 0.5f, iam_ease_out_cubic);
	frames(10);
	float mid_t = c.time();
	frames(25);
	CHECK(mid_t > 0.3f && mid_t < 0.8f, "tween_to moving (%.3f)", mid_t);
	CHECK(c.time() == 0.8f && near(value(c), 0.8f, 1e-4f) && c.is_paused(), "tween_to lands and holds paused (%.3f)", c.time());
	CHECK(g_marker_hits == 1, "marker crossed once (%d)", g_marker_hits);
	c.tween_to(0.2f, 0.0f);
	frames(1);
	CHECK(c.time() == 0.2f, "zero-duration tween_to jumps (%.3f)", c.time());
	c.stop();
	c.tween_to(0.6f, 0.2f);
	frames(20);
	CHECK(c.time() == 0.6f, "tween_to works from a stopped instance (%.3f)", c.time());

	// --- labels
	CHECK(iam_clip_label_time(LIN, ImHashStr("mid")) == 0.5f, "label time");
	CHECK(near(iam_clip_label_time(LAB, ImHashStr("second")), 1.25f, 1e-4f), "label inside a seq block is offset (%.3f)", iam_clip_label_time(LAB, ImHashStr("second")));
	CHECK(iam_clip_label_time(LIN, ImHashStr("nope")) < 0.0f, "missing label: -1");
	iam_instance d = iam_play(LIN, ImHashStr("d"));
	d.pause();
	CHECK(d.seek_label(ImHashStr("mid")) && d.time() == 0.5f && near(value(d), 0.5f, 1e-4f), "seek_label jumps and re-evaluates");
	CHECK(!d.seek_label(ImHashStr("nope")) && !d.tween_to_label(ImHashStr("nope"), 1.0f), "unknown label returns false");
	CHECK(d.tween_to_label(ImHashStr("mid"), 0.1f), "tween_to_label");

	// --- labels survive save/load (v5)
	CHECK(iam_clip_save(LAB, "clip_control_test.iamclip") == iam_ok, "save");
	iam_clip::begin(LAB).key_float(1, 0.0f, 0.0f).end();  // wipe
	ImGuiID loaded = 0;
	CHECK(iam_clip_load("clip_control_test.iamclip", &loaded) == iam_ok && loaded == LAB, "load");
	CHECK(near(iam_clip_label_time(LAB, ImHashStr("second")), 1.25f, 1e-4f), "label restored by load");
	// Every truncation of the saved file: no crash, and only the reads that stop before the tracks end fail
	{
		FILE* f = fopen("clip_control_test.iamclip", "rb");
		static char buf[1 << 16];
		size_t const n = f ? fread(buf, 1, sizeof(buf), f) : 0;
		if (f) fclose(f);
		int failed = 0, loaded_ok = 0;
		for (size_t cut = 0; cut < n; cut++) {
			FILE* t = fopen("clip_control_trunc.iamclip", "wb");
			fwrite(buf, 1, cut, t);
			fclose(t);
			ImGuiID id = 0;
			if (iam_clip_load("clip_control_trunc.iamclip", &id) == iam_ok) loaded_ok++; else failed++;
		}
		remove("clip_control_trunc.iamclip");
		ImGuiID id = 0;
		CHECK(n > 0 && failed > 0 && iam_clip_load("clip_control_test.iamclip", &id) == iam_ok && near(iam_clip_label_time(LAB, ImHashStr("second")), 1.25f, 1e-4f),
		      "truncated clip files are rejected without crashing (%d of %d cuts rejected), the full file still loads", failed, (int)n);
	}
	remove("clip_control_test.iamclip");

	// Colour tracks blend like iam_get_blended_color in every space (two sets of key colours)
	{
		bool ok = true;
		for (int pass = 0; pass < 2; pass++)
			for (int sp = iam_col_srgb; sp <= iam_col_oklch; sp++) {
				ImGuiID const clip = ImHashStr("colors") + (ImGuiID)sp;
				ImVec4 const a = pass ? ImVec4(0.2f, 0.9f, 0.1f, 1.0f) : ImVec4(1, 0, 0, 1), b = pass ? ImVec4(0.9f, 0.3f, 0.8f, 0.5f) : ImVec4(0, 0, 1, 1);
				iam_clip::begin(clip).key_color(2, 0.0f, IAM_VEC4_FROM_IM(a), sp).key_color(2, 1.0f, IAM_VEC4_FROM_IM(b), sp).end();
				iam_instance inst = iam_play(clip, clip);
				for (int step = 0; step < 4; step++) {
					frames(7);
					iam_vec4 got; inst.get_color(2, &got, sp);
					ImVec4 const g = IAM_VEC4_TO_IM(got), e = IAM_VEC4_TO_IM(iam_get_blended_color(IAM_VEC4_FROM_IM(a), IAM_VEC4_FROM_IM(b), inst.time(), sp));
					if (!(near(g.x, e.x, 1e-5f) && near(g.y, e.y, 1e-5f) && near(g.z, e.z, 1e-5f) && near(g.w, e.w, 1e-5f))) {
						ok = false;
						printf("     space %d pass %d t %.3f: got %.4f %.4f %.4f %.4f, expected %.4f %.4f %.4f %.4f\n", sp, pass, inst.time(), g.x, g.y, g.z, g.w, e.x, e.y, e.z, e.w);
					}
				}
				inst.destroy();
			}
		CHECK(ok, "colour tracks match iam_get_blended_color in every space");
	}

	// ---------------- Destroyed instances are removed: the others keep their own state ----------------
	{
		iam_instance insts[10];
		for (int i = 0; i < 10; i++) { insts[i] = iam_play(LIN, ImHashStr("compact") + (ImGuiID)i); insts[i].seek(0.05f * i); }
		for (int i = 0; i < 10; i += 2) insts[i].destroy();
		frames(3);  // compaction moves the instances that remain
		bool ok = true;
		for (int i = 0; i < 10; i++) {
			iam_instance const inst(ImHashStr("compact") + (ImGuiID)i);
			if ((i % 2 == 0) == inst.valid()) ok = false;
			if (i % 2 && !near(value(inst), 0.05f * i + 3 * io.DeltaTime, 1e-3f)) ok = false;
		}
		// Replaying a destroyed id gives a fresh instance
		iam_instance const again = iam_play(LIN, ImHashStr("compact"));
		frames(1);
		CHECK(ok && again.valid() && near(value(again), io.DeltaTime, 1e-3f), "destroyed instances are removed, the others keep their time and values");
		// A state machine switching for many frames reuses its layer instances instead of piling up destroyed ones
		ImGuiID const M = ImHashStr("compact_m");
		for (int f = 0; f < 400; f++) { ImGui::NewFrame(); iam_update_begin_frame(); iam_state_play(M, (f / 5) % 2 ? LIN : LOOP, 0.0f); iam_clip_update(io.DeltaTime); ImGui::Render(); }
		float v = -1.0f;
		CHECK(iam_state_get_float(M, 1, &v) && v >= 0.0f && v <= 1.0f, "state machine still reads after 80 switches (%.3f)", v);
	}

	ImGui::DestroyContext();
	printf("%s (%d failures)\n", g_fail ? "FAILED" : "ALL PASSED", g_fail);
	return g_fail ? 1 : 0;
}
