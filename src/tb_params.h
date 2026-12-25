// Written by tools/panel.py: do not edit. The order and the ids are permanent.
#pragma once
#include "mpc_plugin.h"
namespace tb {
enum Param {
    p_volume, p_pattern, p_tempo, p_swing, p_scale, p_trans, p_dial, p_mode, p_row, p_play, p_rec, p_stop,
    p_tap, p_tkey, p_up, p_down, p_write, p_patset, p_keyb, p_shift, p_left, p_right, p_metro, p_tune,
    p_start, p_protect, p_follow, p_keys, p_ch1, p_ch2, p_velo, p_bend, p_view, p_bank, p_octave, p_song,
    p_songpos, p_sview, p_slane, p_sf1, p_sf2, p_sf3, p_sf4, p_sf5, p_sf6, p_sf7, p_sf8, p_sf9,
    p_sf10, p_sf11, p_sf12, p_sf13, p_sf14, p_sf15, p_sf16, p_sk1, p_sk2, p_sk3, p_sk4, p_sk5,
    p_sk6, p_sk7, p_sk8, p_sk9, p_sk10, p_sk11, p_sk12, p_sk13, p_sk14, p_sk15, p_sk16, p_p1_porta,
    p_p1_bal, p_p1_ofs, p_p1_fine, p_p1_cut, p_p1_res, p_p1_eg, p_p1_dec, p_p1_lev, p_p1_drv, p_p1_dep, p_p1_time, p_p1_osc1,
    p_p1_osc2, p_p1_mod, p_p1_mot, p_p1_dist, p_p1_fx, p_p1_len, p_p1_att, p_p1_rel, p_p1_acc, p_p1_pan, p_p1_lrate, p_p1_ldep,
    p_p1_ldest, p_p1_lwave, p_p1_lsync, p_p1_lkey, p_p1_mute, p_p1_lane, p_p1_k1, p_p1_k2, p_p1_km, p_p1_kq, p_p1_kf, p_p1_s1,
    p_p1_s2, p_p1_s3, p_p1_s4, p_p1_s5, p_p1_s6, p_p1_s7, p_p1_s8, p_p1_s9, p_p1_s10, p_p1_s11, p_p1_s12, p_p1_s13,
    p_p1_s14, p_p1_s15, p_p1_s16, p_p1_f1, p_p1_f2, p_p1_f3, p_p1_f4, p_p1_f5, p_p1_f6, p_p1_f7, p_p1_f8, p_p1_f9,
    p_p1_f10, p_p1_f11, p_p1_f12, p_p1_f13, p_p1_f14, p_p1_f15, p_p1_f16, p_p2_porta, p_p2_bal, p_p2_ofs, p_p2_fine, p_p2_cut,
    p_p2_res, p_p2_eg, p_p2_dec, p_p2_lev, p_p2_drv, p_p2_dep, p_p2_time, p_p2_osc1, p_p2_osc2, p_p2_mod, p_p2_mot, p_p2_dist,
    p_p2_fx, p_p2_len, p_p2_att, p_p2_rel, p_p2_acc, p_p2_pan, p_p2_lrate, p_p2_ldep, p_p2_ldest, p_p2_lwave, p_p2_lsync, p_p2_lkey,
    p_p2_mute, p_p2_lane, p_p2_k1, p_p2_k2, p_p2_km, p_p2_kq, p_p2_kf, p_p2_s1, p_p2_s2, p_p2_s3, p_p2_s4, p_p2_s5,
    p_p2_s6, p_p2_s7, p_p2_s8, p_p2_s9, p_p2_s10, p_p2_s11, p_p2_s12, p_p2_s13, p_p2_s14, p_p2_s15, p_p2_s16, p_p2_f1,
    p_p2_f2, p_p2_f3, p_p2_f4, p_p2_f5, p_p2_f6, p_p2_f7, p_p2_f8, p_p2_f9, p_p2_f10, p_p2_f11, p_p2_f12, p_p2_f13,
    p_p2_f14, p_p2_f15, p_p2_f16, p_d1, p_d2, p_d3, p_info, p_peak, p_beat, p_bars, p_wlamp, p_p1_orig,
    p_p1_l1, p_p1_l2, p_p1_l3, p_p1_l4, p_p1_l5, p_p1_l6, p_p1_l7, p_p1_l8, p_p1_l9, p_p1_l10, p_p1_l11, p_p1_l12,
    p_p1_l13, p_p1_l14, p_p1_l15, p_p1_l16, p_p2_orig, p_p2_l1, p_p2_l2, p_p2_l3, p_p2_l4, p_p2_l5, p_p2_l6, p_p2_l7,
    p_p2_l8, p_p2_l9, p_p2_l10, p_p2_l11, p_p2_l12, p_p2_l13, p_p2_l14, p_p2_l15, p_p2_l16, p_sl1, p_sl2, p_sl3,
    p_sl4, p_sl5, p_sl6, p_sl7, p_sl8, p_sl9, p_sl10, p_sl11, p_sl12, p_sl13, p_sl14, p_sl15,
    p_sl16, Count,
};
constexpr int kKnobs = 12, kStepLanes = 6, kPart = p_p2_porta - p_p1_porta;     // a part-2 parameter = its part-1 twin + kPart
constexpr int kSoundCount = 61;
constexpr int kSound[kSoundCount] = {3, 4, 5, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 139, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156, 157, 158, 159, 160, 161, 162, 163, 164, 165, 166, 167};
constexpr const char* kSegChars = " 0123456789AbCdEFGHiJLnoPrStUuy-=";
constexpr const char* kSegDots = "AbCdPSFG01";
constexpr int kTimes = 16, kGates = 16, kRolls = 6;
constexpr const char* kTimeText[] = {"1/4", "1/3", "1/2", "2/3", "3/4", "1", "1.33", "1.5", "2", "2.5", "3", "4", "5", "6", "7", "8"};
constexpr const char* kGateText[] = {"1/4", "1/2", "3/4", "1", "1.5", "2", "3", "4", "6", "8", "12", "16", "24", "32", "48", "64"};
constexpr const char* kRollText[] = {"1", "2", "3", "4", "6", "8"};
constexpr const char* kUnit[] = {"%", "", "", "%", "", "st", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "ct", "", "", "", "", "", "", "%", "st", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "%", "%", "st", "ct", "%", "%", "%", "%", "%", "%", "%", "%", "", "", "", "", "", "", "", "", "", "%", "", "", "%", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "%", "%", "st", "ct", "%", "%", "%", "%", "%", "%", "%", "%", "", "", "", "", "", "", "", "", "", "%", "", "", "%", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", ""};
inline void declare(mpc::Plugin& p)
{
    p.addParam(mpc::floatParam("volume", "Volume", 0.0, 100.0, 80.0, "", 0));
    p.addParam(mpc::intParam("pattern", "Pattern", 1, 64, 1));
    p.addParam(mpc::intParam("tempo", "Tempo", 19, 300, 19));
    p.addParam(mpc::intParam("swing", "Swing", 50, 75, 50));
    p.addParam(mpc::choiceParam("scale", "Scale", {"16 x 1/16", "16 x 1/32", "12 x Triplet"}, 0));
    p.addParam(mpc::intParam("trans", "Transpose", -24, 24, 0));
    p.addParam(mpc::floatParam("dial", "Dial", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::choiceParam("mode", "Mode", {"Pattern", "Song", "Global", "MIDI"}, 0));
    p.addParam(mpc::intParam("row", "Row", 1, 5, 1));
    p.addParam(mpc::boolParam("play", "Play", false));
    p.addParam(mpc::boolParam("rec", "Record", false));
    p.addParam(mpc::boolParam("stop", "Stop", false));
    p.addParam(mpc::boolParam("tap", "Tap / Rest", false));
    p.addParam(mpc::boolParam("tkey", "Transpose / Tie", false));
    p.addParam(mpc::boolParam("up", "Row Up", false));
    p.addParam(mpc::boolParam("down", "Row Down", false));
    p.addParam(mpc::boolParam("write", "Write", false));
    p.addParam(mpc::boolParam("patset", "Pattern Set", false));
    p.addParam(mpc::boolParam("keyb", "Keyboard", false));
    p.addParam(mpc::boolParam("shift", "Shift", false));
    p.addParam(mpc::boolParam("left", "Select Left", false));
    p.addParam(mpc::boolParam("right", "Select Right", false));
    p.addParam(mpc::choiceParam("metro", "Metronome", {"Off", "Recording", "On"}, 0));
    p.addParam(mpc::intParam("tune", "Tune", -100, 100, 0));
    p.addParam(mpc::choiceParam("start", "Start", {"With MPC", "By Hand"}, 0));
    p.addParam(mpc::boolParam("protect", "Protect", false));
    p.addParam(mpc::boolParam("follow", "Follow", false));
    p.addParam(mpc::choiceParam("keys", "MIDI Keys", {"Split at C4", "Part 1", "Part 2", "Both Parts", "Channels", "Transpose", "Patterns"}, 0));
    p.addParam(mpc::intParam("ch1", "Part 1 Channel", 1, 16, 1));
    p.addParam(mpc::intParam("ch2", "Part 2 Channel", 1, 16, 2));
    p.addParam(mpc::floatParam("velo", "Velocity", 0.0, 100.0, 40.0, "", 0));
    p.addParam(mpc::intParam("bend", "Bend Range", 0, 24, 2));
    p.addParam(mpc::intParam("view", "Bar", 1, 4, 1));
    p.addParam(mpc::intParam("bank", "Pattern Bank", 1, 4, 1));
    p.addParam(mpc::intParam("octave", "Keyboard Octave", -3, 3, 0));
    p.addParam(mpc::boolParam("song", "Song", false));
    p.addParam(mpc::intParam("songpos", "Song Position", 1, 64, 1));
    p.addParam(mpc::intParam("sview", "Song Page", 1, 4, 1));
    p.addParam(mpc::choiceParam("slane", "Song Lane", {"Pattern", "Repeats", "Pitch Ofs"}, 0));
    p.addParam(mpc::floatParam("sf1", "Song Fader 1", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("sf2", "Song Fader 2", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("sf3", "Song Fader 3", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("sf4", "Song Fader 4", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("sf5", "Song Fader 5", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("sf6", "Song Fader 6", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("sf7", "Song Fader 7", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("sf8", "Song Fader 8", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("sf9", "Song Fader 9", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("sf10", "Song Fader 10", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("sf11", "Song Fader 11", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("sf12", "Song Fader 12", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("sf13", "Song Fader 13", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("sf14", "Song Fader 14", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("sf15", "Song Fader 15", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("sf16", "Song Fader 16", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::boolParam("sk1", "Song Key 1", false));
    p.addParam(mpc::boolParam("sk2", "Song Key 2", false));
    p.addParam(mpc::boolParam("sk3", "Song Key 3", false));
    p.addParam(mpc::boolParam("sk4", "Song Key 4", false));
    p.addParam(mpc::boolParam("sk5", "Song Key 5", false));
    p.addParam(mpc::boolParam("sk6", "Song Key 6", false));
    p.addParam(mpc::boolParam("sk7", "Song Key 7", false));
    p.addParam(mpc::boolParam("sk8", "Song Key 8", false));
    p.addParam(mpc::boolParam("sk9", "Song Key 9", false));
    p.addParam(mpc::boolParam("sk10", "Song Key 10", false));
    p.addParam(mpc::boolParam("sk11", "Song Key 11", false));
    p.addParam(mpc::boolParam("sk12", "Song Key 12", false));
    p.addParam(mpc::boolParam("sk13", "Song Key 13", false));
    p.addParam(mpc::boolParam("sk14", "Song Key 14", false));
    p.addParam(mpc::boolParam("sk15", "Song Key 15", false));
    p.addParam(mpc::boolParam("sk16", "Song Key 16", false));
    p.addParam(mpc::floatParam("p1_porta", "P1 Portamento", 0.0, 100.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_bal", "P1 OSC Balance", -100.0, 100.0, 0.0, "", 0));
    p.addParam(mpc::intParam("p1_ofs", "P1 OSC2 Pitch", -12, 48, 0));
    p.addParam(mpc::floatParam("p1_fine", "P1 OSC2 Fine", -50.0, 50.0, 6.0, "", 0));
    p.addParam(mpc::floatParam("p1_cut", "P1 Cutoff", 0.0, 100.0, 60.0, "", 0));
    p.addParam(mpc::floatParam("p1_res", "P1 Resonance", 0.0, 100.0, 30.0, "", 0));
    p.addParam(mpc::floatParam("p1_eg", "P1 EG Int", -100.0, 100.0, 30.0, "", 0));
    p.addParam(mpc::floatParam("p1_dec", "P1 Decay", 0.0, 100.0, 40.0, "", 0));
    p.addParam(mpc::floatParam("p1_lev", "P1 Level", 0.0, 100.0, 80.0, "", 0));
    p.addParam(mpc::floatParam("p1_drv", "P1 Drive", 0.0, 100.0, 40.0, "", 0));
    p.addParam(mpc::floatParam("p1_dep", "P1 Depth", 0.0, 100.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_time", "P1 Time", 0.0, 100.0, 60.0, "", 0));
    p.addParam(mpc::choiceParam("p1_osc1", "P1 OSC1", {"Saw", "Square", "Triangle", "Noise"}, 0));
    p.addParam(mpc::choiceParam("p1_osc2", "P1 OSC2", {"Saw", "Square", "Triangle"}, 0));
    p.addParam(mpc::choiceParam("p1_mod", "P1 OSC Mod", {"Off", "Ring", "Sync", "Deci"}, 0));
    p.addParam(mpc::choiceParam("p1_mot", "P1 Motion Seq", {"Off", "Smooth", "Trig Hold"}, 0));
    p.addParam(mpc::boolParam("p1_dist", "P1 Distortion", false));
    p.addParam(mpc::choiceParam("p1_fx", "P1 Effect", {"Tempo Delay", "Chorus/Flanger"}, 0));
    p.addParam(mpc::intParam("p1_len", "P1 Last Step", 1, 64, 16));
    p.addParam(mpc::floatParam("p1_att", "P1 Attack", 0.0, 100.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_rel", "P1 Release", 0.0, 100.0, 10.0, "", 0));
    p.addParam(mpc::floatParam("p1_acc", "P1 Accent", 0.0, 100.0, 50.0, "", 0));
    p.addParam(mpc::floatParam("p1_pan", "P1 Pan", -100.0, 100.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_lrate", "P1 LFO Rate", 0.0, 100.0, 50.0, "", 0));
    p.addParam(mpc::floatParam("p1_ldep", "P1 LFO Depth", -100.0, 100.0, 0.0, "", 0));
    p.addParam(mpc::choiceParam("p1_ldest", "P1 LFO To", {"Pitch", "OSC2 Pitch", "Balance", "Cutoff", "Resonance", "Level", "Pan"}, 3));
    p.addParam(mpc::choiceParam("p1_lwave", "P1 LFO Wave", {"Triangle", "Saw Up", "Saw Down", "Square", "Random"}, 0));
    p.addParam(mpc::boolParam("p1_lsync", "P1 LFO Sync", false));
    p.addParam(mpc::boolParam("p1_lkey", "P1 LFO Restart", false));
    p.addParam(mpc::boolParam("p1_mute", "P1 Mute", false));
    p.addParam(mpc::choiceParam("p1_lane", "P1 Lane", {"Pitch", "Gate", "Accent", "Slide", "Roll", "Chance", "Portamento", "OSC Balance", "OSC2 Pitch", "OSC2 Fine", "Cutoff", "Resonance", "EG Int", "Decay", "Level", "Drive", "Depth", "Time"}, 0));
    p.addParam(mpc::boolParam("p1_k1", "P1 OSC1 Key", false));
    p.addParam(mpc::boolParam("p1_k2", "P1 OSC2 Key", false));
    p.addParam(mpc::boolParam("p1_km", "P1 OSC Mod Key", false));
    p.addParam(mpc::boolParam("p1_kq", "P1 Motion Key", false));
    p.addParam(mpc::boolParam("p1_kf", "P1 Type Key", false));
    p.addParam(mpc::boolParam("p1_s1", "P1 Step 1", false));
    p.addParam(mpc::boolParam("p1_s2", "P1 Step 2", false));
    p.addParam(mpc::boolParam("p1_s3", "P1 Step 3", false));
    p.addParam(mpc::boolParam("p1_s4", "P1 Step 4", false));
    p.addParam(mpc::boolParam("p1_s5", "P1 Step 5", false));
    p.addParam(mpc::boolParam("p1_s6", "P1 Step 6", false));
    p.addParam(mpc::boolParam("p1_s7", "P1 Step 7", false));
    p.addParam(mpc::boolParam("p1_s8", "P1 Step 8", false));
    p.addParam(mpc::boolParam("p1_s9", "P1 Step 9", false));
    p.addParam(mpc::boolParam("p1_s10", "P1 Step 10", false));
    p.addParam(mpc::boolParam("p1_s11", "P1 Step 11", false));
    p.addParam(mpc::boolParam("p1_s12", "P1 Step 12", false));
    p.addParam(mpc::boolParam("p1_s13", "P1 Step 13", false));
    p.addParam(mpc::boolParam("p1_s14", "P1 Step 14", false));
    p.addParam(mpc::boolParam("p1_s15", "P1 Step 15", false));
    p.addParam(mpc::boolParam("p1_s16", "P1 Step 16", false));
    p.addParam(mpc::floatParam("p1_f1", "P1 Fader 1", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_f2", "P1 Fader 2", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_f3", "P1 Fader 3", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_f4", "P1 Fader 4", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_f5", "P1 Fader 5", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_f6", "P1 Fader 6", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_f7", "P1 Fader 7", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_f8", "P1 Fader 8", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_f9", "P1 Fader 9", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_f10", "P1 Fader 10", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_f11", "P1 Fader 11", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_f12", "P1 Fader 12", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_f13", "P1 Fader 13", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_f14", "P1 Fader 14", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_f15", "P1 Fader 15", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p1_f16", "P1 Fader 16", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_porta", "P2 Portamento", 0.0, 100.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_bal", "P2 OSC Balance", -100.0, 100.0, 0.0, "", 0));
    p.addParam(mpc::intParam("p2_ofs", "P2 OSC2 Pitch", -12, 48, 0));
    p.addParam(mpc::floatParam("p2_fine", "P2 OSC2 Fine", -50.0, 50.0, 6.0, "", 0));
    p.addParam(mpc::floatParam("p2_cut", "P2 Cutoff", 0.0, 100.0, 60.0, "", 0));
    p.addParam(mpc::floatParam("p2_res", "P2 Resonance", 0.0, 100.0, 30.0, "", 0));
    p.addParam(mpc::floatParam("p2_eg", "P2 EG Int", -100.0, 100.0, 30.0, "", 0));
    p.addParam(mpc::floatParam("p2_dec", "P2 Decay", 0.0, 100.0, 40.0, "", 0));
    p.addParam(mpc::floatParam("p2_lev", "P2 Level", 0.0, 100.0, 80.0, "", 0));
    p.addParam(mpc::floatParam("p2_drv", "P2 Drive", 0.0, 100.0, 40.0, "", 0));
    p.addParam(mpc::floatParam("p2_dep", "P2 Depth", 0.0, 100.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_time", "P2 Time", 0.0, 100.0, 60.0, "", 0));
    p.addParam(mpc::choiceParam("p2_osc1", "P2 OSC1", {"Saw", "Square", "Triangle", "Noise"}, 0));
    p.addParam(mpc::choiceParam("p2_osc2", "P2 OSC2", {"Saw", "Square", "Triangle"}, 0));
    p.addParam(mpc::choiceParam("p2_mod", "P2 OSC Mod", {"Off", "Ring", "Sync", "Deci"}, 0));
    p.addParam(mpc::choiceParam("p2_mot", "P2 Motion Seq", {"Off", "Smooth", "Trig Hold"}, 0));
    p.addParam(mpc::boolParam("p2_dist", "P2 Distortion", false));
    p.addParam(mpc::choiceParam("p2_fx", "P2 Effect", {"Tempo Delay", "Chorus/Flanger"}, 0));
    p.addParam(mpc::intParam("p2_len", "P2 Last Step", 1, 64, 16));
    p.addParam(mpc::floatParam("p2_att", "P2 Attack", 0.0, 100.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_rel", "P2 Release", 0.0, 100.0, 10.0, "", 0));
    p.addParam(mpc::floatParam("p2_acc", "P2 Accent", 0.0, 100.0, 50.0, "", 0));
    p.addParam(mpc::floatParam("p2_pan", "P2 Pan", -100.0, 100.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_lrate", "P2 LFO Rate", 0.0, 100.0, 50.0, "", 0));
    p.addParam(mpc::floatParam("p2_ldep", "P2 LFO Depth", -100.0, 100.0, 0.0, "", 0));
    p.addParam(mpc::choiceParam("p2_ldest", "P2 LFO To", {"Pitch", "OSC2 Pitch", "Balance", "Cutoff", "Resonance", "Level", "Pan"}, 3));
    p.addParam(mpc::choiceParam("p2_lwave", "P2 LFO Wave", {"Triangle", "Saw Up", "Saw Down", "Square", "Random"}, 0));
    p.addParam(mpc::boolParam("p2_lsync", "P2 LFO Sync", false));
    p.addParam(mpc::boolParam("p2_lkey", "P2 LFO Restart", false));
    p.addParam(mpc::boolParam("p2_mute", "P2 Mute", false));
    p.addParam(mpc::choiceParam("p2_lane", "P2 Lane", {"Pitch", "Gate", "Accent", "Slide", "Roll", "Chance", "Portamento", "OSC Balance", "OSC2 Pitch", "OSC2 Fine", "Cutoff", "Resonance", "EG Int", "Decay", "Level", "Drive", "Depth", "Time"}, 0));
    p.addParam(mpc::boolParam("p2_k1", "P2 OSC1 Key", false));
    p.addParam(mpc::boolParam("p2_k2", "P2 OSC2 Key", false));
    p.addParam(mpc::boolParam("p2_km", "P2 OSC Mod Key", false));
    p.addParam(mpc::boolParam("p2_kq", "P2 Motion Key", false));
    p.addParam(mpc::boolParam("p2_kf", "P2 Type Key", false));
    p.addParam(mpc::boolParam("p2_s1", "P2 Step 1", false));
    p.addParam(mpc::boolParam("p2_s2", "P2 Step 2", false));
    p.addParam(mpc::boolParam("p2_s3", "P2 Step 3", false));
    p.addParam(mpc::boolParam("p2_s4", "P2 Step 4", false));
    p.addParam(mpc::boolParam("p2_s5", "P2 Step 5", false));
    p.addParam(mpc::boolParam("p2_s6", "P2 Step 6", false));
    p.addParam(mpc::boolParam("p2_s7", "P2 Step 7", false));
    p.addParam(mpc::boolParam("p2_s8", "P2 Step 8", false));
    p.addParam(mpc::boolParam("p2_s9", "P2 Step 9", false));
    p.addParam(mpc::boolParam("p2_s10", "P2 Step 10", false));
    p.addParam(mpc::boolParam("p2_s11", "P2 Step 11", false));
    p.addParam(mpc::boolParam("p2_s12", "P2 Step 12", false));
    p.addParam(mpc::boolParam("p2_s13", "P2 Step 13", false));
    p.addParam(mpc::boolParam("p2_s14", "P2 Step 14", false));
    p.addParam(mpc::boolParam("p2_s15", "P2 Step 15", false));
    p.addParam(mpc::boolParam("p2_s16", "P2 Step 16", false));
    p.addParam(mpc::floatParam("p2_f1", "P2 Fader 1", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_f2", "P2 Fader 2", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_f3", "P2 Fader 3", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_f4", "P2 Fader 4", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_f5", "P2 Fader 5", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_f6", "P2 Fader 6", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_f7", "P2 Fader 7", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_f8", "P2 Fader 8", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_f9", "P2 Fader 9", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_f10", "P2 Fader 10", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_f11", "P2 Fader 11", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_f12", "P2 Fader 12", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_f13", "P2 Fader 13", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_f14", "P2 Fader 14", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_f15", "P2 Fader 15", 0.0, 1.0, 0.0, "", 0));
    p.addParam(mpc::floatParam("p2_f16", "P2 Fader 16", 0.0, 1.0, 0.0, "", 0));
    { auto q = mpc::intParam("d1", "Digit 1", 0, 42, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("d2", "Digit 2", 0, 42, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("d3", "Digit 3", 0, 42, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("info", "Read-out", 0, 999, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("peak", "Peak", 0, 1, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("beat", "Beat", 0, 1, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("bars", "Bar Lamps", 0, 24, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("wlamp", "Write Lamp", 0, 1, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p1_orig", "P1 Original Value", 0, 1, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p1_l1", "P1 Lamp 1", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p1_l2", "P1 Lamp 2", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p1_l3", "P1 Lamp 3", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p1_l4", "P1 Lamp 4", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p1_l5", "P1 Lamp 5", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p1_l6", "P1 Lamp 6", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p1_l7", "P1 Lamp 7", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p1_l8", "P1 Lamp 8", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p1_l9", "P1 Lamp 9", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p1_l10", "P1 Lamp 10", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p1_l11", "P1 Lamp 11", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p1_l12", "P1 Lamp 12", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p1_l13", "P1 Lamp 13", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p1_l14", "P1 Lamp 14", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p1_l15", "P1 Lamp 15", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p1_l16", "P1 Lamp 16", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p2_orig", "P2 Original Value", 0, 1, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p2_l1", "P2 Lamp 1", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p2_l2", "P2 Lamp 2", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p2_l3", "P2 Lamp 3", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p2_l4", "P2 Lamp 4", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p2_l5", "P2 Lamp 5", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p2_l6", "P2 Lamp 6", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p2_l7", "P2 Lamp 7", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p2_l8", "P2 Lamp 8", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p2_l9", "P2 Lamp 9", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p2_l10", "P2 Lamp 10", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p2_l11", "P2 Lamp 11", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p2_l12", "P2 Lamp 12", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p2_l13", "P2 Lamp 13", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p2_l14", "P2 Lamp 14", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p2_l15", "P2 Lamp 15", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("p2_l16", "P2 Lamp 16", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("sl1", "Song Lamp 1", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("sl2", "Song Lamp 2", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("sl3", "Song Lamp 3", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("sl4", "Song Lamp 4", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("sl5", "Song Lamp 5", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("sl6", "Song Lamp 6", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("sl7", "Song Lamp 7", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("sl8", "Song Lamp 8", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("sl9", "Song Lamp 9", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("sl10", "Song Lamp 10", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("sl11", "Song Lamp 11", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("sl12", "Song Lamp 12", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("sl13", "Song Lamp 13", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("sl14", "Song Lamp 14", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("sl15", "Song Lamp 15", 0, 3, 0); q.automatable = false; p.addParam(q); }
    { auto q = mpc::intParam("sl16", "Song Lamp 16", 0, 3, 0); q.automatable = false; p.addParam(q); }
}
}  // namespace tb
