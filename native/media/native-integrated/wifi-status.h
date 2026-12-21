/* SPDX-License-Identifier: GPL-3.0-only
 * Connection and persistence are independent facts. A connected saved
 * profile can remain transaction-idle until a new setup request is made.
 */
#ifndef QC5_WIFI_STATUS_H
#define QC5_WIFI_STATUS_H
struct qws_status {const char *wifi,*setup;};
static struct qws_status qws_status(const char *phase,const char *state)
{
 struct qws_status out={"driver_in_avvio","esito_da_verificare"};
 if(!strcmp(phase,"connected\n")){
  out.wifi="wifi_connesso";out.setup="configurazione_in_uso";
  if(!strcmp(state,"wifi_salvato_sd\n"))out.setup="completata_locale";
  else if(!strcmp(state,"wifi_connesso_salvataggio_non_confermato\n"))out.setup="salvataggio_da_verificare";
 }else if(!strcmp(phase,"hotspot\n")){
  out.wifi="hotspot_attivo";out.setup="attesa_wifi";
 }else if(!strcmp(phase,"connecting\n")){
  out.wifi="connessione_in_corso";out.setup="attesa_wifi";
 }else if(!strcmp(phase,"stopped\n")){
  out.wifi="wifi_disconnesso";out.setup="attesa_wifi";
 }
 if(!strcmp(state,"wifi_non_connesso\n"))out.setup="connessione_non_riuscita";
 else if(!strcmp(state,"richiesta_non_accettata\n"))out.setup="richiesta_non_accettata";
 return out;
}
#endif
