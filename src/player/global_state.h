#ifndef GLOBAL_STATE_H
#define GLOBAL_STATE_H

struct DownloadStatus {
    int  percent        = 0;
    bool isDownloading  = false;
    char currentFileName[64] = "";
};

extern DownloadStatus dlStatus;

#endif
