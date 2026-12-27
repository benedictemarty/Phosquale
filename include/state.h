/* SPDX-License-Identifier: EUPL-1.2 */
/* Instantanés : la machine entière, avec ROM, cartouche, cassette et disquettes. Fichiers .sqs, indépendants du compilateur. */
#ifndef PHOSQUALE_STATE_H
#define PHOSQUALE_STATE_H
#include "config.h"

#define STATE_DIR "etats"
#define STATE_QUICK STATE_DIR "/rapide.sqs"
/* STATE_NOTICE : repris, mais une disquette ne correspond plus à son fichier ; msg dit où iront les prochaines écritures */
typedef enum { STATE_FAILED, STATE_OK, STATE_NOTICE } state_result_t;

bool state_save(squale_t *m, const config_t *c, const char *path, char msg[MSG_CAP]);
bool state_save_new(squale_t *m, const config_t *c, char msg[MSG_CAP]);      /* etats/etat0001.sqs, 0002... */
/* Les disquettes en place sont d'abord écrites si elles ont changé. En cas d'échec, la machine ne change pas. */
state_result_t state_load(squale_t *m, config_t *c, const char *path, char msg[MSG_CAP]);
#endif
