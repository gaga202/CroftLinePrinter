#pragma once
#include "Arduino.h"
#include <map>
typedef int esp_ble_addr_type_t; enum { BLE_ADDR_TYPE_PUBLIC=0, BLE_ADDR_TYPE_RANDOM=1 };
class BLEUUID { public: std::string u; BLEUUID(uint16_t v){char b[40];snprintf(b,40,"0000%04x-0000-1000-8000-00805f9b34fb",v);u=b;} std::string toString(){return u;} bool equals(const BLEUUID&o)const{return u==o.u;} };
class BLEAddress { public: std::string a; BLEAddress(std::string s):a(s){} std::string toString(){return a;} };
class BLEAdvertisedDevice { public: std::string getName(){return "MX10";} BLEAddress getAddress(){return BLEAddress("aa:bb");} bool haveServiceUUID(){return true;} bool isAdvertisingService(BLEUUID){return true;} };
class BLEAdvertisedDeviceCallbacks { public: virtual ~BLEAdvertisedDeviceCallbacks(){} virtual void onResult(BLEAdvertisedDevice d)=0; };
class BLEScan { public: BLEAdvertisedDeviceCallbacks* cb=nullptr; void setAdvertisedDeviceCallbacks(BLEAdvertisedDeviceCallbacks*c){cb=c;} void setActiveScan(bool){} void setInterval(int){} void setWindow(int){}
 int start(uint32_t,bool){BLEAdvertisedDevice d; cb->onResult(d); return 0;} void stop(){} void clearResults(){} };
class BLERemoteCharacteristic;
typedef void (*notify_callback)(BLERemoteCharacteristic*,uint8_t*,size_t,bool);
extern std::string g_sent;
class BLERemoteCharacteristic { public: BLEUUID id; BLERemoteCharacteristic(uint16_t v):id(v){} BLEUUID getUUID(){return id;} bool canNotify(){return true;}
 void registerForNotify(notify_callback){} void writeValue(uint8_t*d,size_t n,bool=false){g_sent.append((char*)d,n);} };
class BLERemoteService { public: std::map<std::string,BLERemoteCharacteristic*> m; BLEUUID getUUID(){return BLEUUID(0xae30);}
 BLERemoteCharacteristic* getCharacteristic(BLEUUID u){ auto it=m.find(u.u); return it==m.end()?nullptr:it->second;} std::map<std::string,BLERemoteCharacteristic*>* getCharacteristics(){return &m;} };
class BLEClient; class BLEClientCallbacks { public: virtual ~BLEClientCallbacks(){} virtual void onConnect(BLEClient*)=0; virtual void onDisconnect(BLEClient*)=0; };
class BLEClient { public: BLERemoteService svc; std::map<std::string,BLERemoteService*> all; BLEClient(){ for(uint16_t v: {0xae01,0xae02,0xae03}) svc.m[BLEUUID(v).u]=new BLERemoteCharacteristic(v); all[BLEUUID(0xae30).u]=&svc;}
 void setClientCallbacks(BLEClientCallbacks*){} bool connect(BLEAdvertisedDevice*){return true;} bool connect(BLEAddress,esp_ble_addr_type_t=BLE_ADDR_TYPE_PUBLIC){return true;}
 bool isConnected(){return true;} void disconnect(){} uint16_t getMTU(){return 247;} bool setMTU(uint16_t){return true;}
 BLERemoteService* getService(BLEUUID u){ auto it=all.find(u.u); return it==all.end()?nullptr:it->second;} std::map<std::string,BLERemoteService*>* getServices(){return &all;} };
class BLEDevice { public: static void init(std::string){} static int setMTU(uint16_t){return 0;} static BLEScan* getScan(){static BLEScan s; return &s;} static BLEClient* createClient(){return new BLEClient;} };
