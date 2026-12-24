// ZQuest's sounds and MIDIs of 2.55 and 3.0 quests (zq_sounds.h), and the windows to edit one (Dear ImGui): ports of
// upstream's src/zq/dialog/sfxdata.cpp and midieditor.cpp.
//
// Sounds 1 to 255 are where 2.53 has them (customsfxdata, sfx_string, customsfxflag), those past them in the store
// (zq_q255_store.h), with every OGG file and every whole name. A sound is either samples or an OGG file.
//
// Written for the port (ported logic from upstream ZQuest Classic 3.0, GPL; no jwin or Allegro code).

#include "precompiled.h" //always first

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zquest.h"
#include "zq_misc.h"
#include "midi.h"
#include "sfx.h"
#include "zsys.h"
#include "mem_debug.h"
#include "q30_audio.h"
#include "zcmusic_port.h"
#include "zcport/ui.h"
#include "zq_ask.h"
#include "zq_options.h"
#include "zq_q255_store.h"
#include "zq_sounds.h"
#include "zq_writers.h"

#include <imgui.h>

extern bool saved;
extern SAMPLE customsfxdata[WAV_COUNT];
extern byte customsfxflag[WAV_COUNT>>3];
extern DATAFILE *sfxdata;

bool zq255_quest_is_newer();                                                            // q255_store_zq.cpp

namespace
{

const int LAST_SOUND = Q30_MAX_SFX - 1;

dword le32(const std::vector<byte> &d, size_t at) { return d[at] | d[at + 1] << 8 | d[at + 2] << 16 | (dword)d[at + 3] << 24; }
int le16(const std::vector<byte> &d, size_t at) { return d[at] | d[at + 1] << 8; }

bool tag(const std::vector<byte> &d, size_t at, const char *t) { return at + 4 <= d.size() && !memcmp(&d[at], t, 4); }

bool ends_with(const std::string &s, const char *end)
{
    const size_t n = strlen(end);

    if(s.size() < n)
        return false;

    for(size_t i = 0; i < n; ++i)
        if(tolower((unsigned char)s[s.size() - n + i]) != end[i])
            return false;

    return true;
}

bool read_file(const char *path, std::vector<byte> &d, std::string &why)
{
    FILE *f = fopen(path, "rb");

    if(!f)
    {
        why = "the file could not be opened";
        return false;
    }

    d.clear();
    byte b[16384];

    for(size_t n; (n = fread(b, 1, sizeof(b), f)) > 0;)
        d.insert(d.end(), b, b + n);

    const bool ok = !ferror(f);
    fclose(f);

    if(!ok)
        why = "the file could not be read";

    return ok;
}

bool write_file(const char *path, const std::vector<byte> &d, std::string &why)
{
    FILE *f = fopen(path, "wb");
    const bool ok = f && (d.empty() || fwrite(&d[0], 1, d.size(), f) == d.size());

    if((f && fclose(f)) || !ok)
    {
        why = "the file could not be written";
        return false;
    }

    return true;
}

// ---- a sound ----------------------------------------------------------------------------------------

struct Sound
{
    std::string name;
    int bits, freq;
    bool stereo;
    std::vector<byte> pcm;              // its samples, as Allegro keeps them (unsigned, 8 or 16 bits)
    std::vector<byte> ogg;              // or its OGG file
    bool standard;                      // ZQuest's own sound of this number (in a format whose files leave those out)

    Sound() : bits(8), freq(22050), stereo(false), standard(false) {}
    bool empty() const { return pcm.empty() && ogg.empty(); }
    int frame() const { return (bits == 8 ? 1 : 2) * (stereo ? 2 : 1); }
};

std::string number_name(int id)
{
    char b[16];
    snprintf(b, sizeof(b), "s%03d", id);
    return b;
}

std::string standard_name(int id) { return id > 0 && id < Z35 ? std::string(old_sfx_string[id - 1]) : number_name(id); }

void take_samples(Sound &s, const SAMPLE &from)
{
    s.bits = from.bits == 8 ? 8 : 16;
    s.stereo = from.stereo != 0;
    s.freq = from.freq;
    const byte *p = (const byte *)from.data;
    s.pcm.assign(p, p + (size_t)from.len * s.frame());
}

Sound sound_of(int id)
{
    Sound s;
    s.name = zq_sound_name(id);
    const SAMPLE *p = q30_sfx_slot(id);

    if(p && p->data && p->len)
    {
        take_samples(s, *p);
        s.standard = !zq_sounds_counted() && id < WAV_COUNT && !get_bit(customsfxflag, id - 1);
    }
    else
    {
        const std::map<int, std::vector<byte> >::const_iterator it = zq255.ogg_sfx.find(id);

        if(it != zq255.ogg_sfx.end())
            s.ogg = it->second;
    }

    return s;
}

Sound standard_sound(int id)
{
    Sound s;
    s.name = standard_name(id);

    if(id > 0 && id < Z35)
    {
        const SAMPLE *p = (const SAMPLE *)sfxdata[id].dat;

        if(p && p->data && p->len)
            take_samples(s, *p);
    }

    s.standard = true;
    return s;
}

void set_flag(int id, const Sound *s)
{
    if(id >= WAV_COUNT)
        return;

    // the older files: whether this sound is in them; the newer ones: whether it has samples here
    const SAMPLE *p = q30_sfx_slot(id);
    set_bit(customsfxflag, id - 1, zq_sounds_counted() ? p->data && p->len : !(s && s->standard));
}

void put_sound(int id, const Sound &s)
{
    SAMPLE *p = q30_sfx_slot(id);

    if(!p)
        return;

    if(p->data)
        zc_free(p->data);

    memset(p, 0, sizeof(*p));
    p->bits = 8;
    p->freq = 22050;
    p->priority = 128;

    if(!s.pcm.empty())
    {
        // 2.53's files hold whole words: an odd last byte would end the sound with a click (its change_sfx)
        size_t len = s.pcm.size() / s.frame();

        while(!zq_sounds_counted() && len * s.frame() % 2)
            --len;

        p->data = len ? zc_malloc(len * s.frame()) : NULL;

        if(p->data)
        {
            memcpy(p->data, &s.pcm[0], len * s.frame());
            p->bits = s.bits;
            p->stereo = s.stereo;
            p->freq = s.freq;
            p->len = p->loop_end = (unsigned long)len;
        }
    }

    if(!s.ogg.empty())
        zq255.ogg_sfx[id] = s.ogg;
    else
        zq255.ogg_sfx.erase(id);

    zq_set_sound_name(id, s.name);
    set_flag(id, &s);

    if(zq_sounds_counted() && zq255.sfx_count < id)
        zq255.sfx_count = id;

    saved = false;
}

// A number the quest's file doesn't have.
void forget_sound(int id)
{
    put_sound(id, Sound());
    zq255.sfx_names.erase(id);

    if(id < WAV_COUNT)
    {
        memset(sfx_string[id], 0, 37);
        strcpy(sfx_string[id], standard_name(id).c_str());
    }
}

// The samples of an OGG file, as Allegro keeps them.
bool decode(const Sound &s, Sound &out)
{
    short *pcm = NULL;
    int channels = 0, rate = 0, frames = 0;

    if(s.ogg.empty() || !zcmusic_port_decode_ogg_sample(&s.ogg[0], (long)s.ogg.size(), &pcm, &channels, &rate, &frames) || !pcm)
        return false;

    out = Sound();
    out.name = s.name;
    out.bits = 16;
    out.stereo = channels >= 2;
    out.freq = rate;
    const int take = out.stereo ? 2 : 1;
    out.pcm.resize((size_t)frames * take * 2);

    for(int i = 0; i < frames; ++i)
        for(int c = 0; c < take; ++c)
        {
            const word w = (word)(pcm[(size_t)i * channels + c] ^ 0x8000);
            memcpy(&out.pcm[((size_t)i * take + c) * 2], &w, 2);
        }

    free(pcm);
    return true;
}

// A WAV file: 8, 16, 24 and 32 bits and floating point, one or two channels. More than 16 bits become 16.
bool read_wav(const std::vector<byte> &d, Sound &s, std::string &why)
{
    int format = 0, channels = 0, bits = 0;
    dword rate = 0;

    for(size_t at = 12; at + 8 <= d.size();)
    {
        const size_t body = at + 8, len = (std::min)((size_t)le32(d, at + 4), d.size() - body);

        if(tag(d, at, "fmt ") && len >= 16)
        {
            format = le16(d, body);
            channels = le16(d, body + 2);
            rate = le32(d, body + 4);
            bits = le16(d, body + 14);

            if(format == 0xFFFE && len >= 26)
                format = le16(d, body + 24);
        }
        else if(tag(d, at, "data"))
        {
            const bool real = format == 3 && bits == 32;

            if(!(real || (format == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32))) || channels < 1 || channels > 2 || !rate ||
               rate > 0x7FFFFFFF)
            {
                why = "this kind of .wav file can't be read (it takes uncompressed sound with one or two channels)";
                return false;
            }

            const size_t step = bits / 8, values = len / (step * channels) * channels;

            if(!values)
            {
                why = "there is no sound in the file";
                return false;
            }

            s.bits = bits == 8 ? 8 : 16;
            s.stereo = channels == 2;
            s.freq = (int)rate;
            s.ogg.clear();
            s.pcm.resize(values * (bits == 8 ? 1 : 2));

            if(bits == 8)
                memcpy(&s.pcm[0], &d[body], values);
            else
                for(size_t i = 0; i < values; ++i)
                {
                    int v = le16(d, body + i * step + step - 2);      // the upper 16 bits

                    if(real)
                    {
                        const dword u = le32(d, body + i * 4);
                        float f;
                        memcpy(&f, &u, 4);
                        v = (int)((f > 1.0f ? 1.0f : f >= -1.0f ? f : -1.0f) * 32767.0f);
                    }

                    const word w = (word)(v ^ 0x8000);
                    memcpy(&s.pcm[i * 2], &w, 2);
                }

            return true;
        }

        at = body + len + (len & 1);
    }

    why = "there is no sound in the file";
    return false;
}

bool load_sound(const char *path, Sound &s, std::string &why)
{
    std::vector<byte> d;

    if(!read_file(path, d, why))
        return false;

    Sound got;

    if(tag(d, 0, "OggS"))
    {
        Sound check;
        got.ogg.swap(d);

        if(!decode(got, check))
        {
            why = "this .ogg file holds no Vorbis sound that can be read";
            return false;
        }
    }
    else if(tag(d, 0, "RIFF") && tag(d, 8, "WAVE"))
    {
        if(!read_wav(d, got, why))
            return false;
    }
    else
    {
        why = "it is neither a .wav nor an .ogg file";
        return false;
    }

    if(!got.ogg.empty() && !zq_sounds_counted())
    {
        // (this quest's format has no OGG sounds: its samples then)
        Sound plain;

        if(!decode(got, plain))
            return false;

        got = plain;
    }

    // named after the file, up to its first point
    std::string n = get_filename(path);
    n = n.substr(0, n.find('.'));
    got.name = n.substr(0, zq_sounds_counted() ? 255 : 35);
    s = got;
    return true;
}

void put32(std::vector<byte> &o, dword v)
{
    for(int i = 0; i < 4; ++i)
        o.push_back((byte)(v >> i * 8));
}

void put16(std::vector<byte> &o, int v)
{
    o.push_back((byte)v);
    o.push_back((byte)(v >> 8));
}

void put_tag(std::vector<byte> &o, const char *t) { o.insert(o.end(), t, t + 4); }

bool save_sound(const Sound &s, const char *path, std::string &why)
{
    if(s.empty())
    {
        why = "there is no sound to save";
        return false;
    }

    if(ends_with(path, ".ogg"))
    {
        if(s.ogg.empty())
        {
            why = "a sound that is no .ogg can only be saved as a .wav file";
            return false;
        }

        return write_file(path, s.ogg, why);
    }

    Sound plain;

    if(s.ogg.empty())
        plain = s;
    else if(!decode(s, plain))
    {
        why = "its .ogg data can't be read";
        return false;
    }

    std::vector<byte> o;
    const dword size = (dword)plain.pcm.size();
    put_tag(o, "RIFF");
    put32(o, 36 + size + (size & 1));
    put_tag(o, "WAVE");
    put_tag(o, "fmt ");
    put32(o, 16);
    put16(o, 1);
    put16(o, plain.stereo ? 2 : 1);
    put32(o, (dword)plain.freq);
    put32(o, (dword)plain.freq * plain.frame());
    put16(o, plain.frame());
    put16(o, plain.bits);
    put_tag(o, "data");
    put32(o, size);

    if(plain.bits == 8)
        o.insert(o.end(), plain.pcm.begin(), plain.pcm.end());
    else
        for(size_t i = 0; i + 1 < plain.pcm.size(); i += 2)
        {
            word w;
            memcpy(&w, &plain.pcm[i], 2);
            put16(o, w ^ 0x8000);
        }

    if(size & 1)
        o.push_back(0);

    return write_file(path, o, why);
}

std::string about(const Sound &s)
{
    if(s.empty())
        return "[Empty]\n";

    int rate = s.freq, frames = s.pcm.empty() ? 0 : (int)(s.pcm.size() / s.frame());
    char b[200];

    if(!s.ogg.empty())
    {
        rate = 0;
        zcmusic_port_ogg_length(&s.ogg[0], (long)s.ogg.size(), &rate, &frames);
        snprintf(b, sizeof(b), "Type: .ogg\nLength: %.2f seconds\nFrequency: %d Hz\nSize: %d KB\n", rate ? (double)frames / rate : 0.0, rate,
                 (int)((s.ogg.size() + 1023) / 1024));
    }
    else
        snprintf(b, sizeof(b), "Type: .wav\nLength: %.2f seconds\nFrequency: %d Hz\nChannels: %d\nBits: %d\nSize: %d KB\n",
                 rate ? (double)frames / rate : 0.0, rate, s.stereo ? 2 : 1, s.bits, (int)((s.pcm.size() + 1023) / 1024));

    return b;
}

// ---- hearing one ----

Sound g_heard;                          // (its samples stay while it plays)
SAMPLE g_playing;
int g_voice = -1;

void hush()
{
    if(g_playing.data)
        stop_sample(&g_playing);

    memset(&g_playing, 0, sizeof(g_playing));
    g_voice = -1;
}

bool is_heard() { return g_playing.data && g_voice >= 0 && voice_check(g_voice) == &g_playing && voice_get_position(g_voice) >= 0; }

bool hear(const Sound &s)
{
    hush();

    if(s.ogg.empty())
        g_heard = s;
    else if(!decode(s, g_heard))
        return false;

    if(g_heard.pcm.empty())
        return false;

    g_playing.bits = g_heard.bits;
    g_playing.stereo = g_heard.stereo;
    g_playing.freq = g_heard.freq;
    g_playing.priority = 255;
    g_playing.len = g_playing.loop_end = (unsigned long)(g_heard.pcm.size() / g_heard.frame());
    g_playing.data = &g_heard.pcm[0];
    g_voice = play_sample(&g_playing, 255, 128, 1000, 0);
    return g_voice >= 0;
}

} // namespace

// ---- the sounds of the quest ---------------------------------------------------------------------------

bool zq_sounds_counted() { return zq255_quest_is_newer() && zq255.sfx_count >= 0; }

int zq_sound_limit() { return zq_sounds_counted() ? LAST_SOUND : WAV_COUNT - 1; }

int zq_sound_count()
{
    if(!zq_sounds_counted())
        return WAV_COUNT - 1;

    int n = (std::max)(0, (std::min)(zq255.sfx_count, LAST_SOUND));

    // (one that 2.53's dialogs gave a sound counts too)
    for(int i = WAV_COUNT - 1; i > n; --i)
        if(!zq_sound_empty(i))
            n = i;

    return n;
}

std::string zq_sound_own_name(int id)
{
    const std::map<int, std::string>::const_iterator it = zq255.sfx_names.find(id);
    const std::string whole = it == zq255.sfx_names.end() ? std::string() : it->second;

    if(id <= 0 || id >= WAV_COUNT)
        return whole;

    // 2.53's dialogs know 35 characters of it: when those changed, they are the name now
    const std::string shown(sfx_string[id], strnlen(sfx_string[id], 36)), start(whole.c_str(), strnlen(whole.c_str(), 35));
    return (start.empty() ? shown == standard_name(id) : shown == start) ? whole : shown;
}

std::string zq_sound_name(int id)
{
    // (where each sound of the file has its name, none is none, as 3.0 shows it; else 2.53's names are there)
    const std::string own = zq_sound_own_name(id);
    return !own.empty() || zq_sounds_counted() || id <= 0 || id >= WAV_COUNT ? own : std::string(sfx_string[id], strnlen(sfx_string[id], 36));
}

void zq_set_sound_name(int id, const std::string &name)
{
    if(id <= 0 || id > LAST_SOUND)
        return;

    if(zq_sounds_counted() && !name.empty())
        zq255.sfx_names[id] = name.substr(0, 255);
    else
        zq255.sfx_names.erase(id);

    if(id < WAV_COUNT)
    {
        memset(sfx_string[id], 0, 37);
        strncpy(sfx_string[id], name.c_str(), 35);
    }
}

bool zq_sound_empty(int id)
{
    const SAMPLE *p = q30_sfx_slot(id);

    if(p && p->data && p->len)
        return false;

    const std::map<int, std::vector<byte> >::const_iterator it = zq255.ogg_sfx.find(id);
    return it == zq255.ogg_sfx.end() || it->second.empty();
}

std::string zq_sound_about(int id) { return about(sound_of(id)); }

bool zq_sound_copy(int to, int from)
{
    if(to < 1 || to > zq_sound_limit() || from < 1 || from > zq_sound_count())
        return false;

    Sound s = sound_of(from);
    s.standard = false;
    put_sound(to, s);
    return true;
}

bool zq_sound_clear(int id)
{
    if(id < 1 || id > zq_sound_limit())
        return false;

    Sound s;
    s.name = zq_sounds_counted() ? std::string() : number_name(id);
    put_sound(id, s);
    return true;
}

bool zq_sound_swap(int a, int b)
{
    const int n = zq_sound_count();

    if(!zq_sounds_counted() || a < 1 || b < 1 || a > n || b > n)
        return false;

    const std::string x = zq_sound_own_name(a), y = zq_sound_own_name(b);
    std::swap(*q30_sfx_slot(a), *q30_sfx_slot(b));
    std::vector<byte> ogg_a, ogg_b;
    std::map<int, std::vector<byte> >::iterator it = zq255.ogg_sfx.find(a);

    if(it != zq255.ogg_sfx.end())
    {
        ogg_a.swap(it->second);
        zq255.ogg_sfx.erase(it);
    }

    it = zq255.ogg_sfx.find(b);

    if(it != zq255.ogg_sfx.end())
    {
        ogg_b.swap(it->second);
        zq255.ogg_sfx.erase(it);
    }

    if(!ogg_a.empty())
        zq255.ogg_sfx[b].swap(ogg_a);

    if(!ogg_b.empty())
        zq255.ogg_sfx[a].swap(ogg_b);

    zq_set_sound_name(a, y);
    zq_set_sound_name(b, x);
    set_flag(a, NULL);
    set_flag(b, NULL);
    saved = false;
    return true;
}

bool zq_sound_remove(int id)
{
    const int n = zq_sound_count();

    // (the file can hold one more than ZQuest: it would take the place of the last one)
    if(!zq_sounds_counted() || id < 1 || id > n || zq255.sfx_count > LAST_SOUND)
        return false;

    for(int i = id; i < n; ++i)
        zq_sound_swap(i, i + 1);

    forget_sound(n);
    zq255.sfx_count = n - 1;
    return true;
}

int zq_sounds_clean_up()
{
    int gone = 0;

    for(int i = zq_sound_count(); i > 0; --i)
        if(zq_sound_empty(i) && zq_sound_remove(i))
            ++gone;

    return gone;
}

bool zq_sounds_default()
{
    if(!zq_sounds_counted())
        return false;

    for(int i = 1; i <= LAST_SOUND; ++i)
        forget_sound(i);

    zq255.sfx_count = 0;

    for(int i = 1; i < Z35; ++i)
        put_sound(i, standard_sound(i));

    return true;
}

bool zq_sound_load(int id, const char *path, std::string &why)
{
    Sound s;

    if(id < 1 || id > zq_sound_limit() || !load_sound(path, s, why))
        return false;

    put_sound(id, s);
    return true;
}

bool zq_sound_save(int id, const char *path, std::string &why) { return save_sound(sound_of(id), path, why); }

// ---- the window of a sound -----------------------------------------------------------------------------

namespace
{

enum SoundAct { SA_NONE, SA_DEFAULT, SA_SAVE, SA_LOAD, SA_PLAY, SA_STOP };

struct SoundEd
{
    bool open, close, accept, focus, busy, has, heard;
    int act, id, most;
    char name[256];
    std::string about;

    SoundEd() : open(false), close(false), accept(false), focus(false), busy(false), has(false), heard(false), act(SA_NONE), id(0), most(36) { name[0] = 0; }
};

SoundEd g_e;

void act_button(SoundEd &e, const char *label, int act, bool on, const char *what)
{
    ImGui::BeginDisabled(!on);

    if(ImGui::Button(label, ImVec2(110 * zcui::scale(), 0)))
        e.act = act;

    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", what);
}

void sound_layer(void *)
{
    SoundEd &e = g_e;

    if(!e.open || e.busy)
        return;

    const float sc = zcui::scale();
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    if(e.focus)
    {
        ImGui::SetNextWindowFocus();
        e.focus = false;
    }

    char title[320];
    snprintf(title, sizeof(title), "SFX %d: %s###zqsound", e.id, e.name);
    bool open = true;

    if(ImGui::Begin(title, &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::SetNextItemWidth(300 * sc);
        ImGui::InputText("Name", e.name, e.most);
        ImGui::Spacing();
        ImGui::BeginGroup();
        act_button(e, "Default", SA_DEFAULT, true, "ZQuest's own sound of this number (silence, where it has none)");
        act_button(e, "Save...", SA_SAVE, e.has, "As a .wav file, or as an .ogg file if it is one");
        act_button(e, "Load...", SA_LOAD, true, "A .wav or .ogg file. An .ogg file is much smaller, and so the quest is too.");
        act_button(e, "Play", SA_PLAY, e.has, "Hear it");
        act_button(e, "Stop", SA_STOP, e.heard, "Stop it");
        ImGui::EndGroup();
        ImGui::SameLine(0, 24 * sc);
        ImGui::BeginGroup();
        ImGui::TextUnformatted(e.about.c_str());
        ImGui::EndGroup();
        ImGui::Spacing();

        if(ImGui::Button("OK", ImVec2(90 * sc, 0)))
            e.accept = e.close = true;

        ImGui::SameLine();

        if(ImGui::Button("Cancel", ImVec2(90 * sc, 0)))
            e.close = true;

        if(!ImGui::IsAnyItemActive() && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            e.close = true;
    }

    ImGui::End();

    if(!open)
        e.close = true;
}

// Slashes and spaces don't belong in a file's name.
std::string file_name(const std::string &name, const char *end)
{
    std::string n = name;

    for(size_t i = 0; i < n.size(); ++i)
        if(strchr(" \\/:*?\"<>|", n[i]) || (unsigned char)n[i] < 32)
            n[i] = '-';

    return (n.empty() ? std::string("sound") : n.substr(0, 100)) + end;
}

void ask_save(const Sound &s)
{
    std::string why;
    snprintf(temppath, 2048, "%s", file_name(s.name, s.ogg.empty() ? ".wav" : ".ogg").c_str());

    if(!getname("Save SFX file", s.ogg.empty() ? "wav" : "ogg;wav", NULL, temppath, true))
        return;

    if(save_sound(s, temppath, why))
        zq_tell("Success!", std::string("Saved SFX file\n") + temppath);
    else
        zq_tell("Error", std::string("Not saved: ") + why + ".\n" + temppath);
}

bool ask_load(Sound &s)
{
    std::string why;

    if(!getname("Open SFX file", "wav;ogg", NULL, temppath, true))
        return false;

    if(load_sound(temppath, s, why))
        return true;

    zq_tell("Error", std::string("Not loaded: ") + why + ".\n" + temppath);
    return false;
}

} // namespace

bool zq_sound_one_file(int id, bool saving)
{
    if(saving)
    {
        ask_save(sound_of(id));
        return false;
    }

    Sound s;

    if(id < 1 || id > zq_sound_limit() || !ask_load(s))
        return false;

    put_sound(id, s);
    return true;
}

bool zq_sound_window_shown()
{
    return zq255_quest_is_newer() && zcui::available() && (zq_ui_profile_gen() >= 0x255 || zq_sounds_counted());
}

bool zq_sound_edit(int id)
{
    if(id < 1 || id > zq_sound_limit() || !zcui::available())
        return false;

    stop_midi();
    hush();
    set_volume(255, -1);
    const bool is_new = id > zq_sound_count();
    Sound s = is_new ? standard_sound(id) : sound_of(id);

    if(is_new)
        s.standard = false;

    {
        zcui::Lock lock;

        if(g_e.open)
            return false;

        g_e = SoundEd();
        g_e.open = g_e.focus = true;
        g_e.id = id;
        g_e.most = zq_sounds_counted() ? 256 : 36;
        g_e.has = !s.empty();
        g_e.about = about(s);
        snprintf(g_e.name, g_e.most, "%s", s.name.c_str());
    }

    const int layer = zcui::add_layer(sound_layer, NULL, 600);
    zcui::begin_session();

    for(;;)
    {
        zcui::wait_frame(100);
        int act;
        {
            zcui::Lock lock;
            act = g_e.close ? SA_NONE : g_e.act;
            g_e.act = SA_NONE;
            s.name = g_e.name;
            g_e.busy = act == SA_DEFAULT || act == SA_SAVE || act == SA_LOAD;

            if(g_e.close || !zcui::available())
                break;
        }

        bool changed = false;

        switch(act)
        {
        case SA_DEFAULT:
        {
            ZqAsk a;
            a.title = "Reset to default?";
            a.text = "Reset this sound to default settings?";
            a.buttons.push_back("Yes");
            a.buttons.push_back("No");

            if(zq_ask(a) == 0)
            {
                hush();
                s = standard_sound(id);
                s.standard = !zq_sounds_counted();
                changed = true;
            }

            break;
        }

        case SA_SAVE:
            hush();
            ask_save(s);
            break;

        case SA_LOAD:
            hush();
            changed = ask_load(s);
            break;

        case SA_PLAY:
            if(!hear(s))
                zq_tell("Error", "This sound can't be played.");
            break;

        case SA_STOP:
            hush();
            break;
        }

        const std::string text = changed ? about(s) : std::string();
        const bool heard = is_heard();
        zcui::Lock lock;
        g_e.heard = heard;

        if(changed)
        {
            g_e.about = text;
            g_e.has = !s.empty();
            snprintf(g_e.name, g_e.most, "%s", s.name.c_str());
        }

        if(g_e.busy)
        {
            g_e.busy = false;
            g_e.focus = true;
        }
    }

    hush();
    zcui::end_session();
    zcui::remove_layer(layer);
    bool ok;
    {
        zcui::Lock lock;
        g_e.open = false;
        ok = g_e.accept;
    }

    if(!ok)
        return false;

    // (one of ZQuest's own with another name is a sound of the quest's own)
    if(s.standard && s.name != standard_name(id))
        s.standard = false;

    put_sound(id, s);
    return true;
}

// ---- MIDIs -----------------------------------------------------------------------------------------------

int zq_tune_limit() { return zq255_quest_is_newer() ? zq255.tune_limit : MAXCUSTOMTUNES; }

zctune *zq_tune(int i, bool make)
{
    if(i < 1 || i > zq_tune_limit())
        return NULL;

    if(i <= MAXCUSTOMTUNES)
        return &customtunes[i - 1];

    const size_t at = (size_t)(i - MAXCUSTOMTUNES - 1);

    if(at >= zq255.high_tunes.size())
    {
        if(!make)
            return NULL;

        zq255.high_tunes.resize(at + 1);
    }

    return &zq255.high_tunes[at];
}

std::string zq_tune_title(int i)
{
    const zctune *t = zq_tune(i);

    if(!t)
        return "";

    const std::string shown(t->title, strnlen(t->title, 36));
    const std::map<int, std::string>::const_iterator it = zq255.tune_titles.find(i - 1);
    return it != zq255.tune_titles.end() && it->second.substr(0, 35) == shown ? it->second : shown;
}

void zq_set_tune_title(int i, const std::string &title)
{
    zctune *t = zq_tune(i, true);

    if(!t)
        return;

    if(zq_tune_limit() > MAXCUSTOMTUNES && title.size() > 35)
        zq255.tune_titles[i - 1] = title.substr(0, 300);        // (upstream's MIDI_NAME_LENGTH)
    else
        zq255.tune_titles.erase(i - 1);

    memset(t->title, 0, sizeof(t->title));
    strncpy(t->title, title.c_str(), 35);
}

namespace
{

MIDI *copy_midi(const MIDI *o)
{
    MIDI *m = (MIDI *)zc_malloc(sizeof(MIDI));

    if(!m)
        return NULL;

    memset(m, 0, sizeof(*m));
    m->divisions = o->divisions;

    for(int k = 0; k < MIDI_TRACKS; ++k)
        if(o->track[k].data && o->track[k].len > 0)
        {
            m->track[k].data = (unsigned char *)zc_malloc(o->track[k].len);

            if(m->track[k].data)
            {
                memcpy(m->track[k].data, o->track[k].data, o->track[k].len);
                m->track[k].len = o->track[k].len;
            }
        }

    return m;
}

}

bool zq_tune_copy(int to, int from)
{
    const zctune *m = zq_tune(from);

    if(!m || to < 1 || to > zq_tune_limit() || to == from)
        return false;

    const zctune was = *m;              // (making room for a new one moves the others)
    const std::string title = zq_tune_title(from);
    MIDI *copy = was.data && was.format == MFORMAT_MIDI ? copy_midi((const MIDI *)was.data) : NULL;
    zctune *d = zq_tune(to, true);
    d->reset();
    d->start = was.start;
    d->loop_start = was.loop_start;
    d->loop_end = was.loop_end;
    d->loop = was.loop;
    d->volume = was.volume;
    d->flags = was.flags;
    d->format = MFORMAT_MIDI;
    d->data = copy;
    zq_set_tune_title(to, title);
    saved = false;
    return true;
}

bool zq_tune_clear(int i)
{
    zctune *t = zq_tune(i);

    if(!t)
        return i > 0 && i <= zq_tune_limit();

    stop_midi();
    t->reset();
    zq255.tune_titles.erase(i - 1);
    saved = false;
    return true;
}

// ---- the window of a MIDI --------------------------------------------------------------------------------

namespace
{

enum MidiAct { MA_NONE, MA_LOAD, MA_STOP, MA_PLAY, MA_FF, MA_FFF };

struct MidiEd
{
    bool open, close, accept, focus, busy, has;
    int act, id, most;
    char title[304];
    int volume, start, loop_start, loop_end, beats;
    bool loops, no_save;
    std::string time;

    MidiEd() : open(false), close(false), accept(false), focus(false), busy(false), has(false), act(MA_NONE), id(0), most(36), volume(0), start(0),
               loop_start(0), loop_end(0), beats(0), loops(false), no_save(false) { title[0] = 0; }
};

MidiEd g_m;

void midi_button(MidiEd &e, const char *label, int act, bool on, const char *what)
{
    ImGui::BeginDisabled(!on);

    if(ImGui::Button(label, ImVec2(66 * zcui::scale(), 0)))
        e.act = act;

    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", what);
}

void midi_number(const char *label, int &v, const char *what)
{
    ImGui::SetNextItemWidth(110 * zcui::scale());
    ImGui::InputInt(label, &v, 1, 16);
    ImGui::SetItemTooltip("%s", what);
}

void midi_layer(void *)
{
    MidiEd &e = g_m;

    if(!e.open || e.busy)
        return;

    const float sc = zcui::scale();
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    if(e.focus)
    {
        ImGui::SetNextWindowFocus();
        e.focus = false;
    }

    char title[340];
    snprintf(title, sizeof(title), "MIDI %d: %s###zqmidi", e.id, e.title);
    bool open = true;

    if(ImGui::Begin(title, &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize))
    {
        midi_button(e, "Load...", MA_LOAD, true, "A .mid file");
        ImGui::SameLine();
        midi_button(e, "Stop", MA_STOP, e.has, "Stop it");
        ImGui::SameLine();
        midi_button(e, "Play", MA_PLAY, e.has, "Hear it, from its start");
        ImGui::SameLine();
        midi_button(e, ">>", MA_FF, e.has, "16 beats on");
        ImGui::SameLine();
        midi_button(e, ">>>", MA_FFF, e.has, "64 beats on");
        ImGui::Spacing();
        ImGui::Text("MIDI: %s", e.has ? "Loaded" : "Empty");
        ImGui::SameLine(180 * sc);
        ImGui::Text("Position: %d", (int)midi_pos);
        ImGui::Text("Time: %s", e.time.c_str());
        ImGui::SameLine(180 * sc);
        ImGui::Text("Length: %d beats", e.beats);
        ImGui::Spacing();
        ImGui::SetNextItemWidth(300 * sc);
        ImGui::InputText("Name", e.title, e.most);
        midi_number("Volume", e.volume, "0 to 255");
        ImGui::SameLine(200 * sc);
        midi_number("Loop Start", e.loop_start, "The beat it goes on from when it starts over (-1: from its first)");
        midi_number("Start", e.start, "The beat it starts at");
        ImGui::SameLine(200 * sc);
        midi_number("Loop End", e.loop_end, "The beat it starts over at (0 or -1: at its end)");
        ImGui::Checkbox("Loops", &e.loops);
        ImGui::SameLine(200 * sc);
        ImGui::Checkbox("Disable Saving", &e.no_save);
        ImGui::Spacing();

        if(ImGui::Button("OK", ImVec2(90 * sc, 0)))
            e.accept = e.close = true;

        ImGui::SameLine();

        if(ImGui::Button("Cancel", ImVec2(90 * sc, 0)))
            e.close = true;

        if(!ImGui::IsAnyItemActive() && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            e.close = true;
    }

    ImGui::End();

    if(!open)
        e.close = true;
}

// 2.53's bounds (edit_tune)
void bounds(MidiEd &e)
{
    e.volume = vbound(e.volume, 0, 255);
    e.start = vbound(e.start, 0, (std::max)(e.beats - 4, 0));
    e.loop_start = vbound(e.loop_start, -1, (std::max)(e.beats - 4, -1));
    e.loop_end = vbound(e.loop_end, -1, e.beats);

    if(e.loop_end > 0)
        e.loop_end = vbound(e.loop_end, (std::max)(e.loop_start + 4, e.start + 4), e.beats);
}

void play_from(MIDI *m, const MidiEd &e, int step)
{
    int pos = (int)midi_pos;
    stop_midi();
    midi_loop_start = -1;
    midi_loop_end = -1;
    play_midi(m, e.loops);
    set_volume(-1, e.volume);

    if(step && pos > 0)
    {
        const int end = e.loop_end <= 0 ? e.beats : e.loop_end;
        pos = (std::min)(pos + step, end);
    }
    else if(pos < 0)
        pos = e.start;

    if(pos > 0)
        midi_seek(pos);

    midi_loop_start = e.loop_start;
    midi_loop_end = e.loop_end;
}

}

bool zq_tune_window_shown()
{
    return zq255_quest_is_newer() && zcui::available() && (zq_ui_profile_gen() >= 0x300 || zq_tune_limit() > MAXCUSTOMTUNES);
}

bool zq_tune_edit(int i)
{
    if(i < 1 || i > zq_tune_limit() || !zcui::available())
        return false;

    const zctune *t = zq_tune(i);
    MIDI *const was = t ? (MIDI *)t->data : NULL;
    MIDI *data = was;
    midi_info info;
    stop_midi();
    get_midi_info(data, &info);
    {
        zcui::Lock lock;

        if(g_m.open)
            return false;

        g_m = MidiEd();
        g_m.open = g_m.focus = true;
        g_m.id = i;
        g_m.most = zq_tune_limit() > MAXCUSTOMTUNES ? 301 : 36;
        g_m.has = data != NULL;
        g_m.beats = info.len_beats;
        g_m.time = timestr(info.len_sec);
        snprintf(g_m.title, g_m.most, "%s", zq_tune_title(i).c_str());

        if(t)
        {
            g_m.volume = t->volume;
            g_m.start = (int)t->start;
            g_m.loop_start = (int)t->loop_start;
            g_m.loop_end = (int)t->loop_end;
            g_m.loops = t->loop != 0;
            g_m.no_save = (t->flags & tfDISABLESAVE) != 0;
        }
    }

    const int layer = zcui::add_layer(midi_layer, NULL, 600);
    zcui::begin_session();
    MidiEd now;

    for(;;)
    {
        zcui::wait_frame(100);
        int act;
        {
            zcui::Lock lock;
            act = g_m.close ? MA_NONE : g_m.act;
            g_m.act = MA_NONE;
            g_m.busy = act == MA_LOAD;

            if(act != MA_NONE || g_m.close)
            {
                bounds(g_m);
                now = g_m;
            }

            if(g_m.close || !zcui::available())
                break;
        }

        switch(act)
        {
        case MA_LOAD:
            if(getname("Load tune", "mid", NULL, temppath, true))
            {
                stop_midi();
                packfile_password("");
                MIDI *got = load_midi(temppath);

                if(!got)
                    zq_tell("Error", std::string("Error Loading Tune!\n") + temppath);
                else
                {
                    if(data && data != was)
                        destroy_midi(data);

                    data = got;
                    get_midi_info(data, &info);
                    std::string n = get_filename(temppath);
                    n = n.substr(0, n.rfind('.'));
                    zcui::Lock lock;
                    g_m.has = true;
                    g_m.beats = info.len_beats;
                    g_m.time = timestr(info.len_sec);
                    snprintf(g_m.title, g_m.most, "%s", n.c_str());
                }
            }

            {
                zcui::Lock lock;
                g_m.busy = false;
                g_m.focus = true;
            }

            break;

        case MA_STOP:
            stop_midi();
            break;

        case MA_PLAY:
        case MA_FF:
        case MA_FFF:
            play_from(data, now, act == MA_PLAY ? 0 : act == MA_FF ? 16 : 64);
            break;
        }
    }

    stop_midi();
    zcui::end_session();
    zcui::remove_layer(layer);
    {
        zcui::Lock lock;
        g_m.open = false;
    }

    if(!now.accept)
    {
        if(data && data != was)
            destroy_midi(data);

        return false;
    }

    zctune *d = zq_tune(i, true);
    d->volume = (short)now.volume;
    d->loop = now.loops ? 1 : 0;
    d->start = now.start;
    d->loop_start = now.loop_start;
    d->loop_end = now.loop_end;
    d->format = MFORMAT_MIDI;
    d->flags = (byte)((d->flags & ~tfDISABLESAVE) | (now.no_save ? tfDISABLESAVE : 0));

    if(data != was)
    {
        if(was)
            destroy_midi(was);

        d->data = data;
    }

    zq_set_tune_title(i, now.title);
    saved = false;
    return true;
}

// ---- what a save asks: whether they changed ----------------------------------------------------------------
//
// 2.53's writers know of its own 255 sounds and 252 MIDIs, their samples and the first 35 characters of a name.

namespace
{

const uint64_t HASH_START = 14695981039346656037ULL;

void add_text(uint64_t *h, int id, const std::string &s)
{
    zq_hash_add(h, &id, sizeof(id));
    zq_hash_add(h, s.c_str(), s.size() + 1);
}

void add_ogg(uint64_t *h, int id, const std::vector<byte> &ogg)
{
    const int f[] = { id, (int)ogg.size() };
    zq_hash_add(h, f, sizeof(f));
    zq_hash_add(h, ogg.empty() ? NULL : &ogg[0], ogg.size());
}

void add_samples(uint64_t *h, int id)
{
    const SAMPLE *p = q30_sfx_slot(id);

    if(!p || !p->data || !p->len)
        return;

    const int f[] = { id, p->bits, p->stereo, (int)p->freq, (int)p->len };
    zq_hash_add(h, f, sizeof(f));
    zq_hash_add(h, p->data, (size_t)p->len * (p->bits == 8 ? 1 : 2) * (p->stereo ? 2 : 1));
}

void add_tune(uint64_t *h, int i, const zctune &t)
{
    if(!t.data || t.format != MFORMAT_MIDI)
        return;

    const MIDI *m = (const MIDI *)t.data;
    const int f[] = { i, (int)t.start, (int)t.loop_start, (int)t.loop_end, t.loop, t.volume, t.flags, m->divisions };
    zq_hash_add(h, f, sizeof(f));
    add_text(h, i, std::string(t.title, strnlen(t.title, sizeof(t.title))));

    for(int k = 0; k < MIDI_TRACKS; ++k)
    {
        const int len = m->track[k].data ? (int)m->track[k].len : 0;
        zq_hash_add(h, &len, sizeof(len));
        zq_hash_add(h, m->track[k].data, (size_t)(len > 0 ? len : 0));
    }
}

void hash_sounds(uint64_t *h)
{
    if(!zq255_quest_is_newer())
        return;

    if(zq_sounds_counted())
    {
        const int n = zq_sound_count();
        zq_hash_add(h, &n, sizeof(n));
    }

    for(std::map<int, std::string>::const_iterator i = zq255.sfx_names.begin(); i != zq255.sfx_names.end(); ++i)
        add_text(h, i->first, i->second);

    for(std::map<int, std::vector<byte> >::const_iterator i = zq255.ogg_sfx.begin(); i != zq255.ogg_sfx.end(); ++i)
        add_ogg(h, i->first, i->second);

    for(int i = WAV_COUNT; i <= LAST_SOUND; ++i)
        add_samples(h, i);
}

void hash_tunes(uint64_t *h)
{
    for(size_t i = 0; i < zq255.high_tunes.size(); ++i)
        add_tune(h, (int)i, zq255.high_tunes[i]);

    for(std::map<int, std::string>::const_iterator i = zq255.tune_titles.begin(); i != zq255.tune_titles.end(); ++i)
        add_text(h, i->first, i->second);
}

ZqStoreHashRegistration g_hash_sounds(ID_SFX, hash_sounds);
ZqStoreHashRegistration g_hash_tunes(ID_MIDIS, hash_tunes);

} // namespace

uint64_t zq_sound_hash(int id)
{
    uint64_t h = HASH_START;
    const std::map<int, std::vector<byte> >::const_iterator it = zq255.ogg_sfx.find(id);
    add_samples(&h, id);

    if(it != zq255.ogg_sfx.end())
        add_ogg(&h, id, it->second);

    return h;
}

uint64_t zq_tune_hash(int i)
{
    uint64_t h = HASH_START;

    if(const zctune *t = zq_tune(i))
        add_tune(&h, i, *t);

    return h;
}
