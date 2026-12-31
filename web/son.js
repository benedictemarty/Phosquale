/* SPDX-License-Identifier: EUPL-1.2 */
/* File d'attente du son : 0,25 s au plus ; part quand 60 ms sont prêtes, se tait quand elle est vide. */
class Son extends AudioWorkletProcessor {
  constructor() {
    super();
    this.f = new Float32Array(16384); this.lu = 0; this.n = 0; this.va = false; this.v = 0;
    this.port.onmessage = e => {
      for (const s of e.data) { if (this.n >= 11025) break; this.f[(this.lu + this.n++) & 16383] = s / 32768; }
    };
  }
  process(entrees, sorties) {
    const s = sorties[0][0];
    if (this.n >= 2646) this.va = true;
    for (let i = 0; i < s.length; i++) {
      if (this.va && this.n) { this.v = this.f[this.lu]; this.lu = (this.lu + 1) & 16383; this.n--; }
      else { this.va = false; this.v *= 0.995; }
      s[i] = this.v;
    }
    return true;
  }
}
registerProcessor('son', Son);
