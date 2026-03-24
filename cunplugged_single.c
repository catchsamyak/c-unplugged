#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h> //to get current dir
#include <sys/stat.h> //to manage dirs

#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

ma_engine engine;
ma_sound currentsong;
int playing=0; //stores whether song is playing

char* current = NULL;

//copies mp3 from src path to dest path
//if dpath doesnt exist it is created
void copymp3(char* dpath, char* spath){
    FILE* s=fopen(spath, "rb");
    //if it doesnt exist it will get created here
    FILE* d=fopen(dpath, "wb");
    char buffer[1500];
    int rbytes;
    while((rbytes=fread(buffer,1,sizeof(buffer),s)) != 0){
        fwrite(buffer,1,rbytes,d);
    }
    fclose(s);
    fclose(d);
    return;
}

//dont forget to free later whatever path you made
char* makepath(char* add1, char* add){
    char* path = malloc(1000);
    strcpy(path,add1);
    strcat(path,add);
    return path;
}

typedef struct song{
    char song[100];
    char author[100];
    char path[1000]; //path to mp3 file that has this song
    struct song* next;
    struct song* prev;
}song;

//makes a copy of the song struct
//req for when sending a song from lib to q
song* makecopy(song* s){
    song* copy = malloc(sizeof(song));
    strcpy(copy->song,s->song);
    strcpy(copy->author,s->author);
    strcpy(copy->path,s->path);
    return copy;
}

//q is a double linked cyclic linked list holding the q of songs
typedef struct q{
    song* initial; //stores first song in q
    song* latest; //stores last song in q (most recently added)
    song* current; //stores song currently being played
    int n; //count of songs
    int started; //contains if q has started or not
}q;

q* my_q;

//to make a song given the name and author
song* createsong(char name[], char by[], char spath[]){
    struct stat st;
    if (stat(spath, &st) != 0){
        printf("invalid path\n");
        return NULL;
    }
    song* new = (song*)malloc(sizeof(song));
    strcpy(new->song,name);
    strcpy(new->author,by);
    strcpy(new->path,spath);
    new->next=NULL;
    new->prev=NULL;
    printf("created new song\n");
    return new;
}

song* filetocreate(char path[]){
    struct stat st;
    if (stat(path, &st) != 0){
        printf("invalid path input\n");
        return NULL;
    }
    char tempsong[100];
    char tempauth[100];
    char temppath[1000];
    FILE* songinput;
    songinput = fopen(path,"r");
    fscanf(songinput, "%99s %99s %999s", tempsong, tempauth, temppath);
    fclose(songinput);
    return createsong(tempsong,tempauth,temppath);
}

//to add to the q (end of the q)
void addtoq(song* s){
    if(s==NULL){
        printf("invalid input\n");
        return;
    }
    if(my_q->n==0){
        my_q->initial=s;
        s->prev=my_q->initial;
        s->next=my_q->initial;
        my_q->latest=s;
        (my_q->n)++;
        printf("added first\n");
        return;
    }
    my_q->latest->next=s;
    s->prev=my_q->latest;
    s->next=my_q->initial;
    my_q->latest=s;
    my_q->initial->prev=my_q->latest;
    (my_q->n)++;
    printf("added\n");
    return;
}

//playcurrent() function that starts playing the current song (to view it you need to do getcurrent)
//this will play the current song
void playcurrent(){
    //stops and uninits the old one
    if(my_q->started==1){
    ma_sound_uninit(&currentsong);
    usleep(200000); //wait
    }
    ma_sound_init_from_file(&engine, my_q->current->path, 0, NULL, NULL, &currentsong);
    ma_sound_start(&currentsong);
    ma_sound_set_looping(&currentsong, MA_TRUE);
    playing = 1;
    return;
}

//stop and pause are not the same
//stop will stop the song from playing and stoptheq from playing anything
//pause will stop the current song from playing 
void pausecurrent(){
    if(my_q->started==0){
        printf("please play something to pause it.\n");
        return;
    }
    if(playing){
        ma_sound_stop(&currentsong);
        playing=0;
        printf("paused\n");
        return;
    }
    printf("already paused\n");
    return;
}

void resumecurrent(){
    if(my_q->started==0){
        printf("please play something to resume it.\n");
        return;
    }
    if(!playing){
        ma_sound_start(&currentsong);
        playing=1;
        printf("resumed\n");
        return;
    }
    printf("already playing\n");
    return;
}

void restartcurrent(){
    if(my_q->started==0){
        printf("please play something to restart it.\n");
        return;
    }
    ma_sound_seek_to_pcm_frame(&currentsong, 0);
    ma_sound_start(&currentsong);
    playing = 1;
    printf("restarted\n");
    return;
}

//to move to the next song in q
void next(){
    if(my_q->started==0){
        printf("cannot move next. not started\n");
        return;
    }
    my_q->current=my_q->current->next;
    //start playing current
    playcurrent();
    return;
}

//to stop the q from previous start
void stopq(){
    if(my_q->started==0){
        printf("cannot stop. didnt even start\n");
        return;
    }
    //stop playing current song
    ma_sound_stop(&currentsong);
    ma_sound_uninit(&currentsong);
    my_q->current=NULL;
    my_q->started=0;
    printf("stopped\n");
    return;
}

//to remove song s from my q
int removefromq(song* s){
    if(s==NULL){
        printf("invalid operation\n");
        return 0;
    }
    int flag=0;
    if(my_q->started==1){
        if(my_q->current==s){
                if(my_q->n!=1){
                    next();
                    printf("moved current ahead before removing\n");
                    flag=1;
                }
        }
    }
    if(my_q->n==1){
        //stop playing current
        stopq();
        free(s);
        my_q->current=NULL;
        my_q->initial=NULL;
        my_q->latest=NULL;
        my_q->started=0;
        (my_q->n)--;
        printf("q had only that song. q is now empty\n");
        return 0;
    }
    if(s==my_q->initial){
        my_q->initial=my_q->initial->next;
        my_q->latest->next = my_q->initial;
    }
    if(s==my_q->latest){
        my_q->latest=my_q->latest->prev;
        my_q->initial->prev = my_q->latest;
    }
    s->prev->next=s->next;
    s->next->prev=s->prev;
    free(s);
    (my_q->n)--;
    printf("removed\n");
    return flag;
}

//to view my q
void viewq(){
    if(my_q->n==0){
        printf("q is empty\n");
        return;
    }
    song* r = my_q->initial;
    int index = 1;
    for(int i=0; i<my_q->n; i++){
        if(r==my_q->current){
        printf("\033[38;5;37msong %d. %s by %s \033[0m\n",index++, r->song, r->author);    
        }
        else{
        printf("song %d. %s by %s\n",index++, r->song, r->author);
        }
        r=r->next;
    }
    return;
}

//to clear my q
void clearq(){
    if(my_q->n==0){
        printf("cannot clear. q is already empty\n");
        return;
    }
    if(my_q->started==1){
    //stop playing
    stopq();
    }
    song* r = my_q->initial;
    for(int i=0; i<my_q->n; i++){
        song* temp = r->next;
        free(r);
        r=temp;
    }
    my_q->n=0;
    my_q->current=NULL;
    my_q->initial=NULL;
    my_q->latest=NULL;
    my_q->started=0;
    printf("cleared q\n");
    return;
}

//to start playing the q from the start
void startq(){
    if(my_q->current==NULL){
        if(my_q->n==0){
            printf("cannot start. q is empty\n");
            return;  
        }
        my_q->current=my_q->initial;
        //start playing current
        playcurrent();
        my_q->started=1;
        printf("started\n");
        return;
    }
    printf("already started\n");
    stopq();
    startq();
    return;
}

//to start the q from this song (no changes to the q)
void startqfrom(song* s){
    if(s==NULL){
        printf("invalid operation\n");
        return;
    }
    if(my_q->current==NULL){
        if(my_q->n==0){
            printf("error: q is empty\n");
          return;  
        }
        my_q->current=s;
        //start playing current
        playcurrent();
        my_q->started=1;
        printf("started\n");
        return;
    }
    printf("already started\n");
    stopq();
    startqfrom(s);
    return;
}

//to see what is currently being played
void getcurrent(){
    if(my_q->current==NULL){
        printf("currently playing nothing. not started\n");
        return;
    }
    printf("\033[38;5;214mnow playing...\033[0m %s by %s\n",my_q->current->song, my_q->current->author);
    //[todo]show the song moving here
    return;
}

//to move to the prev song in q
void prev(){
    if(my_q->current==NULL){
        printf("not started\n");
        return;
    }
    my_q->current=my_q->current->prev;
    //start playing current
    playcurrent();
    return;
}

//like playing something random mid q
//here ideally s should not be in q
//if s is in q then can use startfrom
void playrn(song* s){
    if(s==NULL){
        printf("invalid input\n");
        return;
    }
    if(my_q->n==0){
        addtoq(s);
        startq();
        return;
    }
    if(my_q->started==0){
        addtoq(s);
        song* temp=my_q->latest;
        my_q->latest=my_q->latest->prev;
        my_q->initial=temp;
        startq();
        return;
    }
    else{
    song* temp=my_q->current->next;
    my_q->current->next=s;
    s->prev=my_q->current;
    s->next=temp;
    temp->prev=s;
    (my_q->n)++;
    //VIMP FIX
    if(temp==my_q->initial){
        my_q->latest=s;
    }
    next();
    printf("added song\n");
    return;
    }
}

song* getfromindexq(int index){
    index=index-1;
    if(index<0 || index>(my_q->n-1)){
        printf("invalid index\n");
        return NULL;
    }
    song* r=my_q->initial;
    for(int i=0; i<index; i++){
        r=r->next;
    }
    printf("that is %d. %s by %s\n",index+1, r->song, r->author);
    return r;
}

typedef struct album{
    char album[100]; //name of the album
    int n; //number of songs in sdetails
    char path[1000]; //path to sdetails file
    song** songs; //for if it was already generated
}album;

typedef struct lib{
    song** songs;
    int ns;
    album** albums;
    int na;
}lib;

lib* my_lib;

song** loadsongs(char* path, int* n){
    FILE* sdetails;
    sdetails = fopen(path, "rb");
    fread(n,sizeof(int),1,sdetails);
    if(*n==0){
        fclose(sdetails);
        printf("no songs to load\n");
        return NULL;
    }
    song** songs = malloc((*n)*sizeof(song*));
    for(int i=0; i<(*n); i++){
        song* s = malloc(sizeof(song));
        fread(s,sizeof(song),1,sdetails);
        songs[i]=s;
    }
    fclose(sdetails);
    printf("songs loaded\n");
    return songs;
}

album** loadalbums(char* path, int* n){
    FILE* adetails;
    adetails = fopen(path, "rb");
    fread(n,sizeof(int),1,adetails);
    if(*n==0){
        fclose(adetails);
        printf("no albums to load\n");
        return NULL;
    }
    album** albums = malloc((*n)*sizeof(album*));
    for(int i=0; i<(*n); i++){
        album* a = malloc(sizeof(album));
        fread(a,sizeof(album),1,adetails);
        a->songs=NULL; //intially isnt generated since just loaded
        albums[i]=a;
    }
    fclose(adetails);
    printf("albums loaded\n");
    return albums;
}

song** loadsongsfromalbum(album* a){
    if(a->songs!=NULL){
        return a->songs; //it was already generated previously
    }
    else{
        a->songs=loadsongs(a->path,&(a->n)); //generated first time and now stored
        return a->songs;
    }
}

//basically this is only useful to view albums in lib since we arent using array of albums anywhere else
void viewalbums(album** albums, int n){
    if(n==0){
        printf("no albums to view\n");
        return;
    }
    for(int i=0; i<n; i++){
        printf("album %d. %s\n", i+1, albums[i]->album);
    }
    return;
}

void viewsongs(song** songs, int n){
    if(n==0){
        printf("no songs to view\n");
        return;
    }
    for(int i=0; i<n; i++){
        printf("song %d. %s by %s\n", i+1, songs[i]->song, songs[i]->author);
    }
    return;
}

void addsongtolib(song* s){
    if(s==NULL){
        printf("invalid input\n");
        return;
    }
    (my_lib->ns)++;
    my_lib->songs=realloc(my_lib->songs,(my_lib->ns)*sizeof(song*));
    (my_lib->songs)[my_lib->ns-1]=s;
    //make a copy of the file mp3 (get the path from song struct) and put it in the lib folder
    //in the lib the songmp3s are saved in the format name__author.mp3 (for max safety makesure that no songname ends with _ or authorname starts with _)
    char* path = makepath(current,"/my_lib/");
    char* path1 = makepath(path,s->song);
    char* path2 = makepath(path1,"__");
    char* path3 = makepath(path2,s->author);
    char* path4 = makepath(path3,".mp3");
    copymp3(path4,s->path);
    strcpy(s->path,path4);
    free(path);
    free(path1);
    free(path2);
    free(path3);
    free(path4);
    printf("added song to lib\n");
    return;
}

void removesongfromlib(int n){
    n=n-1;
    if(n<0 || n>=(my_lib->ns)){
        printf("invalid index\n");
        return; 
    }
    (my_lib->ns)--;
    //you also need to delete the file mp3 from the lib folder (get the path from song struct)
    remove(my_lib->songs[n]->path);
    free(my_lib->songs[n]);
    //shift the array and realloc to one less
    for(int i=n; i<(my_lib->ns); i++){
        my_lib->songs[i]=my_lib->songs[i+1];
    }
    my_lib->songs=realloc(my_lib->songs,(my_lib->ns)*sizeof(song*));
    printf("removed song from lib\n");
    return;
}

//album must be created in lib only (unlike for songs)
void createalbuminlib(char name[]){
    for(int i=0; i<my_lib->na; i++){
        if(strcmp(my_lib->albums[i]->album,name)==0){
            printf("album name taken\n");
            return;
        }
    }
    album* a=malloc(sizeof(album));
    strcpy(a->album,name);
    a->n=0;
    a->songs=NULL;

    //make folder in lib for a with blank sdetails file n=0 inside it;
    char* path1 = makepath(current,"/my_lib/");
    char* path2 = makepath(path1,a->album);
    mkdir(path2,0777); //0777 gives all perms
    free(path1);

    //make sdetails.bin and fwrite 0
    char* temp = makepath(path2,"/sdetails.bin");
    strcpy(a->path,temp);
    free(temp);
    free(path2);
    FILE* sdetails;
    sdetails = fopen(a->path, "wb");
    int x=0;
    fwrite(&x,sizeof(int),1,sdetails);
    fclose(sdetails);
    printf("created sdetails for album\n");

    (my_lib->na)++;
    my_lib->albums=realloc(my_lib->albums,(my_lib->na)*sizeof(album*));
    (my_lib->albums)[my_lib->na-1]=a;
    printf("created album in lib\n");
    return;
}

void viewsongsinalbum(int n){
    n=n-1;
    if(n<0 || n>=(my_lib->na)){
        printf("invalid index\n");
        return; 
    }
    if(my_lib->albums[n]->n==0){
        printf("no songs in album to view\n");
        return;
    }
    viewsongs(loadsongsfromalbum(my_lib->albums[n]),my_lib->albums[n]->n);
    return;
}

void addsongtoalbum(song* s, int n){
    if(s==NULL){
        printf("invalid input\n");
        return;
    }
    n=n-1;
    if(n<0 || n>=(my_lib->na)){
        printf("invalid index\n");
        return; 
    }
    my_lib->albums[n]->songs=loadsongsfromalbum(my_lib->albums[n]);
    (my_lib->albums[n]->n)++;
    my_lib->albums[n]->songs=realloc(my_lib->albums[n]->songs,(my_lib->albums[n]->n)*sizeof(song*));
    (my_lib->albums[n]->songs)[(my_lib->albums[n]->n)-1]=s;
    //you also need make a copy of the file mp3 (get the path from song struct) and put it in the album folder
    //in the album the songmp3s are saved in the format name__author.mp3 (for max safety makesure that no songname ends with _ or authorname starts with _)
    char* path = makepath(current,"/my_lib/");
    char* patha = makepath(path,my_lib->albums[n]->album);
    char* pathb = makepath(patha,"/");
    char* path1 = makepath(pathb,s->song);
    char* path2 = makepath(path1,"__");
    char* path3 = makepath(path2,s->author);
    char* path4 = makepath(path3,".mp3");
    copymp3(path4,s->path);
    strcpy(s->path, path4);
    free(path);
    free(patha);
    free(pathb);
    free(path1);
    free(path2);
    free(path3);
    free(path4);
    return;  
}

void removesongfromalbum(int si, int ai){
    ai=ai-1;
    if(ai<0 || ai>=(my_lib->na)){
        printf("invalid album index\n");
        return; 
    }
    si=si-1;
    if(si<0 || si>=(my_lib->albums[ai]->n)){
        printf("invalid song index\n");
        return; 
    }
    my_lib->albums[ai]->songs=loadsongsfromalbum(my_lib->albums[ai]);
    (my_lib->albums[ai]->n)--;
    //you also need to delete the file mp3 from the album folder (get the path from song struct)
    remove(my_lib->albums[ai]->songs[si]->path);
    free(my_lib->albums[ai]->songs[si]);
    //shift the array and realloc to one less
    for(int i=si; i<my_lib->albums[ai]->n; i++){
        my_lib->albums[ai]->songs[i]=my_lib->albums[ai]->songs[i+1];
    }
    my_lib->albums[ai]->songs=realloc(my_lib->albums[ai]->songs,(my_lib->albums[ai]->n)*sizeof(song*));
    return;
}

void updatealbum(int n){
    n=n-1;
    if(n<0 || n>=(my_lib->na)){
        printf("invalid index to update\n");
        return; 
    }
    album* a = my_lib->albums[n];

    //imp if condition -bug fix
    struct stat st;
    if (stat(a->path, &st) == 0){
    //get album songs array and feed it to the file
    FILE* sdetails;
    sdetails = fopen(a->path, "wb");
    fwrite(&(a->n),sizeof(int),1,sdetails);
    for(int i=0; i<(a->n); i++){
        fwrite(a->songs[i],sizeof(song),1,sdetails);
    }
    fclose(sdetails);
    printf("album updated\n");
    }
    return;
}

void removealbumfromlib(int n){
    n=n-1;
    if(n<0 || n>=(my_lib->na)){
        printf("invalid index\n");
        return; 
    }
    //first remove all songs from the album (so they get freed)
    for(int i=my_lib->albums[n]->n; i>0; i--){
        removesongfromalbum(i, n+1);
    }
    //delete the sdetails file
    remove(my_lib->albums[n]->path);
    printf("deleted sdetails\n");
    //if mp3 are there inside they get deleted while removing the song
    //delete the album folder from the lib folder (get the path previously before freeing)
    char* path1 = makepath(current,"/my_lib/");
    char* path2 = makepath(path1,my_lib->albums[n]->album);
    rmdir(path2);
    printf("deleted album folder\n");
    free(path1);
    free(path2);

    free(my_lib->albums[n]->songs);
    free(my_lib->albums[n]);
    //shift the array and realloc to one less
    (my_lib->na)--;
    for(int i=n; i<(my_lib->na); i++){
        my_lib->albums[i]=my_lib->albums[i+1];
    }
    my_lib->albums=realloc(my_lib->albums,(my_lib->na)*sizeof(album*));
    return;
}

// //dont forget to free later whatever path you made
// char* makepath(char* add1, char* add){
//     char* path = malloc(1000);
//     strcpy(path,add1);
//     strcat(path,add);
//     return path;
// }

void loadlib(){
    char* libpath = makepath(current,"/my_lib");

    //check if dir libpath exists
    struct stat st;
    if (stat(libpath, &st) != 0){
    //that means path is invalid 
    //make the dir
    mkdir(libpath,0777); //0777 gives all perms
    printf("created my lib dir\n");

    //make sdetails.bin and fwrite 0
    char* path = makepath(current,"/my_lib/sdetails.bin");
    FILE* sdetails;
    sdetails = fopen(path, "wb");
    int x=0;
    fwrite(&x,sizeof(int),1,sdetails);
    fclose(sdetails);
    printf("created sdetails for my lib\n");
    free(path);

    //make adetails.bin and fwrite 0
    char* path2 = makepath(current,"/my_lib/adetails.bin");
    FILE* adetails;
    adetails = fopen(path2, "wb");
    fwrite(&x,sizeof(int),1,adetails);
    fclose(adetails);
    printf("created adetails for my lib\n");
    free(path2);

    printf("my lib didnt exist. created my lib\n");
    free(libpath);
    loadlib();
    return;
    }
    else{
    free(libpath);
    }

    char* path = makepath(current,"/my_lib/sdetails.bin");
    my_lib->songs=loadsongs(path, &my_lib->ns);
    free(path);

    char* path2 = makepath(current,"/my_lib/adetails.bin");
    my_lib->albums=loadalbums(path2, &my_lib->na);
    free(path2);

    printf("loaded my lib\n");
    return;
}

void viewlib(){
    viewsongs(my_lib->songs,my_lib->ns);
    viewalbums(my_lib->albums,my_lib->na);
    return;
}

void updatelib(){
    FILE* sdetails;
    char* path = makepath(current,"/my_lib/sdetails.bin");
    sdetails = fopen(path, "wb");
    fwrite(&(my_lib->ns),sizeof(int),1,sdetails);
    for(int i=0; i<(my_lib->ns); i++){
        fwrite(my_lib->songs[i],sizeof(song),1,sdetails);
    }
    fclose(sdetails);
    free(path);
    printf("lib songs updated\n");

    //all sdetails.bin files in each album are already upto date cuz we update after every modification
    FILE* adetails;
    char* path2 = makepath(current,"/my_lib/adetails.bin");
    adetails = fopen(path2, "wb");
    fwrite(&(my_lib->na),sizeof(int),1,adetails);
    for(int i=0; i<(my_lib->na); i++){
        fwrite(my_lib->albums[i],sizeof(album),1,adetails);
    }
    fclose(adetails);
    free(path2);
    printf("lib albums updated\n");
    printf("lib updated\n");
    return;
}

void freelib(){
    for(int i=0; i<my_lib->ns; i++){
        free(my_lib->songs[i]);
    }
    free(my_lib->songs);
    printf("freed all songs in lib\n");

    for(int i=0; i<my_lib->na; i++){
        //vimp if condition - fixed bug
        if(my_lib->albums[i]->songs!=NULL){
        for(int j=0; j<my_lib->albums[i]->n; j++){
            free(my_lib->albums[i]->songs[j]);
        }
        free(my_lib->albums[i]->songs);
        }
        free(my_lib->albums[i]);
    }
    free(my_lib->albums);
    printf("freed all albums in lib\n");

    free(my_lib);
    printf("freed my lib\n");
    return;
}


//prints a file line by line
void printfile(char* path){
    //printf("reading %s... \n",path);
    FILE* file;
    file = fopen(path,"rb");
    char action[1500];
    while(fgets(action,sizeof(action),file) != NULL){
        printf("%s",action);
    }
    fclose(file);
    printf("\n");
    //printf("end of file\n");
    return;
}

void appendtemp(char* info){
    FILE* temp;
    char* path = makepath(current,"/temp.txt");
    //this will autocreate if it doesnt exist
    temp = fopen(path, "ab");
    //add a space and append
    char* infowspace=makepath(" ",info);
    fputs(infowspace,temp);
    free(infowspace);
    fclose(temp);
    free(path);
    return;
}

void temptosystemlog(){
    FILE* temp;
    FILE* syslog;
    char* path = makepath(current,"/temp.txt");
    char* path2 = makepath(current,"/syslog.txt");
    temp = fopen(path, "rb");
    //this will autocreate if it doesnt exist
    syslog = fopen(path2, "ab");
    char action[1500];
    while(fgets(action,sizeof(action),temp) != NULL){
        fputs(action,syslog);
    }
    fclose(temp);
    fclose(syslog);
    free(path);
    free(path2);
    printf("added temp to syslog\n");
    return;
}


void deletetemp(){
    char* path = makepath(current,"/temp.txt");
    remove(path);
    free(path);
    printf("deleted temp\n");
    return;
}

void addalbumtoq(int n){
    n=n-1;
    my_lib->albums[n]->songs=loadsongsfromalbum(my_lib->albums[n]);
    for(int i=0; i<my_lib->albums[n]->n; i++){
        addtoq(makecopy(my_lib->albums[n]->songs[i]));
    }
    printf("added album to q\n");
    return;
}

void cunplugged(){
    printf("\033[38;5;129m                                l                                  d\033[0m\n");
    printf("\033[38;5;129m                                l                                  d\033[0m\n");
    printf("\033[38;5;135mc c c   u   u   n n n   p p p   l  u   u  g g g  g g g  e e e  d d d\033[0m\n");
    printf("\033[38;5;141mc       u   u   n   n   p   p   l  u   u  g   g  g   g  e e e  d   d\033[0m\n");
    printf("\033[38;5;147mc c c   u u u   n   n   p p p   l  u u u  g g g  g g g  e e e  d d d\033[0m\n");
    printf("\033[38;5;153m                        p                     g      g              \033[0m\n");
    printf("\033[38;5;153m                        p                 g g g  g g g              \033[0m\n");
    printf("\n");
    char* path = makepath(current,"/info.txt");
    printfile(path);
    free(path);
    return;
}

int main(){
    //getting current dir path
    current = malloc(1000);
    getcwd(current, 1000);

    //necessary initilization of my lib
    my_lib = malloc(sizeof(lib));
    my_lib->songs=NULL;
    my_lib->albums=NULL;
    my_lib->na=0;
    my_lib->ns=0;

    loadlib();
    
    //necessary initilization of my q
    my_q = (q*)malloc(sizeof(q));
    my_q->initial=NULL;
    my_q->latest=NULL;
    my_q->current=NULL;
    my_q->n=0;
    my_q->started=0;
    
    //audo engine init
    ma_engine_init(NULL, &engine);

    //to display necessary info on startup
    cunplugged();

    char command[100]="RANDOM";
    while(strcmp(command,"EXIT")!=0){
        scanf("%99s", command);
        //load command in session log
        appendtemp(command);
        if(strcmp(command,"HELP")==0){
            cunplugged();
            appendtemp("\n");
        }
        else if(strcmp(command,"QADDS")==0){
            char temppath[1000];
            scanf("%999s",temppath);
            addtoq(filetocreate(temppath));
            appendtemp(temppath);
            appendtemp("\n");
        }
        else if(strcmp(command,"QREMOVES")==0){
            int index;
            scanf("%d",&index);
            if(removefromq(getfromindexq(index))){
                getcurrent();
            }
            char intstr[100];
            sprintf(intstr, "%d",index);
            appendtemp(intstr);
            appendtemp("\n");
        }
        else if(strcmp(command,"QVIEW")==0){
            viewq();
            appendtemp("\n");
        }
        else if(strcmp(command,"QSTART")==0){
            startq();
            getcurrent();
            appendtemp("\n");
        }
        else if(strcmp(command,"QSTARTFROM")==0){
            int index;
            scanf("%d",&index);
            startqfrom(getfromindexq(index));
            getcurrent();
            char intstr[100];
            sprintf(intstr, "%d",index);
            appendtemp(intstr);
            appendtemp("\n");
        }
        else if(strcmp(command,"QSTOP")==0){
            stopq();
            appendtemp("\n");
        }
        else if(strcmp(command,"QCLEAR")==0){
            clearq();
            appendtemp("\n");
        }
        else if(strcmp(command,"QCURRENT")==0){
            getcurrent();
            appendtemp("\n");
        }
        else if(strcmp(command,"QNEXT")==0){
            next();
            getcurrent();
            appendtemp("\n");
        }
        else if(strcmp(command,"QPREVIOUS")==0){
            prev();
            getcurrent();
            appendtemp("\n");
        }
        else if(strcmp(command,"SPLAYRN")==0){
            char temppath[1000];
            scanf("%999s",temppath);
            playrn(filetocreate(temppath));
            getcurrent();
            appendtemp(temppath);
            appendtemp("\n");
        }
        else if(strcmp(command,"LVIEW")==0){
            viewlib();
            appendtemp("\n");
        }
        else if(strcmp(command,"LVIEWS")==0){
            viewsongs(my_lib->songs,my_lib->ns);
            for(int i=0; i<my_lib->na; i++){
                printf("from album %d. %s\n",i+1,my_lib->albums[i]->album);
                viewsongsinalbum(i+1);
            }
            appendtemp("\n");
        }
        else if(strcmp(command,"LADDS")==0){
            char temppath[1000];
            scanf("%999s",temppath);
            addsongtolib(filetocreate(temppath));
            appendtemp(temppath);
            appendtemp("\n");
        }
        else if(strcmp(command,"LREMOVES")==0){
            int index;
            scanf("%d",&index);
            removesongfromlib(index);
            char intstr[100];
            sprintf(intstr, "%d",index);
            appendtemp(intstr);
            appendtemp("\n");
        }
        else if(strcmp(command,"LADDA")==0){
            char tempalbum[100];
            scanf("%99s",tempalbum);
            createalbuminlib(tempalbum);
            appendtemp(tempalbum);
            appendtemp("\n");
        }
        else if(strcmp(command,"AVIEW")==0){
            int index;
            scanf("%d",&index);
            viewsongsinalbum(index);
            char intstr[100];
            sprintf(intstr, "%d",index);
            appendtemp(intstr);
            appendtemp("\n");
        }
        else if(strcmp(command,"AADDS")==0){
            char temppath[1000];
            int index;
            scanf("%d",&index);
            scanf("%999s",temppath);
            addsongtoalbum(filetocreate(temppath),index);
            updatealbum(index);
            char intstr[100];
            sprintf(intstr, "%d",index);
            appendtemp(intstr);
            appendtemp(temppath);
            appendtemp("\n");
        }
        else if(strcmp(command,"AREMOVES")==0){
            int aindex;
            scanf("%d",&aindex);
            int sindex;
            scanf("%d",&sindex);
            removesongfromalbum(sindex,aindex);
            updatealbum(aindex);
            char intstr1[100];
            sprintf(intstr1, "%d",aindex);
            appendtemp(intstr1);
            char intstr2[100];
            sprintf(intstr2, "%d",sindex);
            appendtemp(intstr2);
            appendtemp("\n");
        }
        else if(strcmp(command,"LREMOVEA")==0){
            int index;
            scanf("%d",&index);
            removealbumfromlib(index);
            char intstr[100];
            sprintf(intstr, "%d",index);
            appendtemp(intstr);
            appendtemp("\n");
        }
        else if(strcmp(command,"HISTORYC")==0){
            printf("current session command history is...\n");
            char* path = makepath(current,"/temp.txt");
            printfile(path);
            free(path);
            appendtemp("\n");
        }
        else if(strcmp(command,"HISTORY")==0){
            printf("system command history until now is...\n");
            char* path = makepath(current,"/syslog.txt");
            struct stat st;
            if (stat(path, &st) == 0){
            printfile(path);
            }
            free(path);
            char* path2 = makepath(current,"/temp.txt");
            printfile(path2);
            free(path2);
            appendtemp("\n");
        }
        else if(strcmp(command,"QADDSL")==0){
            int index;
            scanf("%d",&index);
            if((index-1)<0 || (index-1)>=(my_lib->ns)){
                printf("invalid index\n");
            }
            else{
            addtoq(makecopy(my_lib->songs[index-1]));
            }
            char intstr[100];
            sprintf(intstr, "%d",index);
            appendtemp(intstr);
            appendtemp("\n");
        }
        else if(strcmp(command,"QADDSA")==0){
            int aindex;
            scanf("%d",&aindex);
            int ai=aindex-1;
            int sindex;
            scanf("%d",&sindex);
            int si=sindex-1;
            if(ai<0 || ai>=(my_lib->na)){
                printf("invalid album index\n"); 
            }
            else if(si<0 || si>=(my_lib->albums[ai]->n)){
                printf("invalid song index\n");
            }
            else{
            my_lib->albums[ai]->songs=loadsongsfromalbum(my_lib->albums[ai]);
            addtoq(makecopy(my_lib->albums[aindex-1]->songs[sindex-1]));
            }
            char intstr1[100];
            sprintf(intstr1, "%d",aindex);
            appendtemp(intstr1);
            char intstr2[100];
            sprintf(intstr2, "%d",sindex);
            appendtemp(intstr2);
            appendtemp("\n");
        }
        else if(strcmp(command,"SLPLAYRN")==0){
            int index;
            scanf("%d",&index);
            if((index-1)<0 || (index-1)>=(my_lib->ns)){
                printf("invalid index\n");
            }
            else{
            playrn(makecopy(my_lib->songs[index-1]));
            getcurrent();
            }            
            char intstr[100];
            sprintf(intstr, "%d",index);
            appendtemp(intstr);
            appendtemp("\n");
        }
        else if(strcmp(command,"SAPLAYRN")==0){
            int aindex;
            scanf("%d",&aindex);
            int ai=aindex-1;
            int sindex;
            scanf("%d",&sindex);
            int si=sindex-1;
            if(ai<0 || ai>=(my_lib->na)){
                printf("invalid album index\n"); 
            }
            else if(si<0 || si>=(my_lib->albums[ai]->n)){
                printf("invalid song index\n");
            }
            else{
            my_lib->albums[ai]->songs=loadsongsfromalbum(my_lib->albums[ai]);
            playrn(makecopy(my_lib->albums[aindex-1]->songs[sindex-1]));
            getcurrent();
            }
            char intstr1[100];
            sprintf(intstr1, "%d",aindex);
            appendtemp(intstr1);
            char intstr2[100];
            sprintf(intstr2, "%d",sindex);
            appendtemp(intstr2);
            appendtemp("\n");
        }
        else if(strcmp(command,"QADDA")==0){
            int index;
            scanf("%d",&index);
            int ai=index-1;
            if(ai<0 || ai>=(my_lib->na)){
                printf("invalid index\n"); 
            }
            else{
            addalbumtoq(index);
            }
            char intstr[100];
            sprintf(intstr, "%d",index);
            appendtemp(intstr);
            appendtemp("\n");
        }
        else if(strcmp(command,"SPAUSE")==0){
            pausecurrent();
            appendtemp("\n");
        }
        else if(strcmp(command,"SRESUME")==0){
            resumecurrent();
            appendtemp("\n");
        }
        else if(strcmp(command,"SRESTART")==0){
            restartcurrent();
            appendtemp("\n");
        }
        else{
            if(strcmp(command,"EXIT")!=0){
            printf("INVALID INPUT\n");
            appendtemp("\n");
            }
        }
    }
    //for after EXIT
    appendtemp("\n\n");

    //now log this session log into system log
    temptosystemlog();

    //deleting the temp file
    deletetemp();

    //clearing out the q
    clearq();

    //freeing my q
    free(my_q);

    ma_engine_uninit(&engine); //engine uninit
    
    //update my lib
    updatelib();

    //now free everything from my lib
    freelib();

    //freeing the varibale that was storing current path
    free(current);
    printf("THANK YOU!\n THE END.\n");
    return 0;
}

//[issue]if you add a song from album/lib to q then we make a copy (which is req), now lets say you delete the song from the album/lib then since we made the copy the name and author will be fine but the path to the mp3 will still be the same and now deleted so the song cant run
//[possible fix]make a deep copy everytime you add to q and store the copied mp3 files in a folder (temp folder) then when clearing the q (which also happens at the end) delete the mp3s and the folder

//[future]add a autonext feature that does next once current song ends
//[future]add playback display to getcurrent()
//[future]variable size array for names in structs and while updating/loading only use those text, no pointers to load/update(efficient): obv cant just store pointers to malloc, need to also save the data (old issue)
//[future]across os
//[future]address limitations
//[future]basically can try to implement any of spotify's features

//[TODOLATER]
//make code modular
//make makefile

//gcc q.c -lpthread -lm -ldl -Wall -Wextra