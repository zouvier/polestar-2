// Display codes apply only to the duct inspection. Keep GLB finishes unchanged.
export function airCircuit(r){
  const n=r.component;
  if(r.class==="Bulkhead fittings"&&n==="Climate demister outlet")return "glass";
  if(r.class==="Bulkhead fittings")return n.startsWith("Climate ")?"case":"";
  if(r.class!=="Cockpit")return "";
  if(/^(Climate (centre riser|face )|(Left|Right) (centre |air outlet|outlet vanes|vent ))/.test(n))return "face";
  if(/^((Left|Right) (demist|glass )|Top defrost|Split demister|Demister plenum)/.test(n))return "glass";
  if(/^(Centre vent frame|Speaker |Dash sensor cap)/.test(n))return "trim";
  return "";
}
export const airColors={face:0x2687ad,glass:0xce771d,case:0x62696e,trim:0x373c41};
export const airAngles={ducts:[1,.84,.23],feed:[.86,-1,-.25],outlets:[1,.32,0]};
