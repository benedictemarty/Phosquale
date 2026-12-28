/* SPDX-License-Identifier: EUPL-1.2 */
/* Pour « make dist » : garde l'ancien fmod, sinon le programme demanderait glibc 2.38 */
__asm__(".symver fmod,fmod@GLIBC_2.2.5");
