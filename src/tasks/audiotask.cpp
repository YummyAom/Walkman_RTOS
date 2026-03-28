#include "audiotask.h"
#include "../drivers/sdcard.h"
#include "../player/UIState.h"
#include "../player/sysevents.h"

Audio audio;
volatile bool isChangingSong = false;
AudioState audioState;

volatile int audioVolume = 15;
static int lastAppliedVolume = -1;

extern std::vector<String> songs;
extern int currentSong;

static bool _paused = false;

static void playSong(int index)
{
    if (songs.empty() || index < 0 || index >= (int)songs.size())
        return;
    isChangingSong = true;
    _paused = false;
    audioState.isPaused = false;
    audio.stopSong();
    if (xSemaphoreTake(sdMutex, pdMS_TO_TICKS(2000)) == pdTRUE)
    {
        audio.connecttoFS(SD, songs[index].c_str());
        xSemaphoreGive(sdMutex);
        Serial.printf("[AUDIO] Playing: %s\n", songs[index].c_str());
    }
    else
    {
        Serial.println("[AUDIO] ERROR: sdMutex timeout");
    }
    isChangingSong = false;
}

void audio_togglePause()
{
    audio.pauseResume();
    _paused = !_paused;
    audioState.isPaused = _paused;

    if (_paused)
        Serial.println("[AUDIO] Paused");
    else
        Serial.println("[AUDIO] Resumed");
}

void audio_task(void *param)
{
    audio.setPinout(26, 25, 22);
    audio.setVolume(audioVolume);
    audio.setBufsize(1024 * 40, 1024 * 8);

    Serial.println("[AUDIO] Waiting for songs...");
    xEventGroupWaitBits(sysEvents, EVT_SONGS_READY, false, true, portMAX_DELAY);
    Serial.println("[AUDIO] Starting playback");

    if (!songs.empty())
        playSong(0);

    uint32_t stoppedAt = 0;
    bool wasRunning = false;

    while (1)
    {
        // ── Volume ───────────────────────────────────────
        int vol = audioVolume;
        if (vol != lastAppliedVolume)
        {
            audio.setVolume(vol);
            lastAppliedVolume = vol;
        }

        // ── Command queue ────────────────────────────────
        AudioCmd cmd = CMD_NONE;
        if (xQueueReceive(audioCmdQueue, &cmd, 0))
        {
            stoppedAt = 0;
            wasRunning = false;
            switch (cmd)
            {
            case CMD_PLAY_FIRST:
                currentSong = 0;
                playSong(0);  // playSong reset _paused เองแล้ว
                break;
            case CMD_NEXT:
                if (!songs.empty())
                {
                    currentSong = (currentSong + 1) % (int)songs.size();
                    playSong(currentSong);
                }
                break;
            case CMD_PREV:
                if (!songs.empty())
                {
                    currentSong = (currentSong == 0) ? (int)songs.size() - 1 : currentSong - 1;
                    playSong(currentSong);
                }
                break;
            case CMD_PLAYPAUSE:
                audio_togglePause();
                break;
            default:
                break;
            }
        }

        // ── Audio loop หรือ yield ────────────────────────
        if (!_paused)
        {
            audio.loop();

            audioState.isRunning  = audio.isRunning();
            audioState.currentTime = audio.getAudioCurrentTime();
            uint32_t dur = audio.getAudioFileDuration();
            if (dur > 0)
                audioState.duration = dur;

            // auto-next เมื่อเพลงจบ
            bool running = audioState.isRunning;
            if (wasRunning && !running && !isChangingSong)
            {
                if (stoppedAt == 0)
                    stoppedAt = millis();
                if (millis() - stoppedAt > 500)
                {
                    stoppedAt = 0;
                    AudioCmd c = CMD_NEXT;
                    xQueueSend(audioCmdQueue, &c, 0);
                }
            }
            else if (running)
            {
                stoppedAt = 0;
            }
            wasRunning = running;
        }
        else
        {
            // paused — yield ให้ IDLE task รีเซ็ต watchdog
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}

void audio_info(const char *info)
{
    Serial.printf("[AUDIO] %s\n", info);
    if (strstr(info, "End of file") && !_paused)
    {
        AudioCmd c = CMD_NEXT;
        xQueueSend(audioCmdQueue, &c, pdMS_TO_TICKS(10));
    }
}