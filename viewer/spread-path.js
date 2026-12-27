// Optional correction to the ordinary linear spread, in vehicle mm.
// Each knot is [advance, dx, dy, dz]. Both sliders use fractions in [0,1].
export function validSpreadPath(path){
  const {rate,knots}=path??{};
  if(!Array.isArray(rate)||rate.length!==2||!rate.every(v=>Number.isFinite(v)&&v>=0)||
     !Array.isArray(knots)||knots.length<2)return false;
  return knots.every((k,i)=>Array.isArray(k)&&k.length===4&&k.every(Number.isFinite)&&
    (i?k[0]>knots[i-1][0]&&k.every((v,j)=>Number.isFinite(v-knots[i-1][j])):k.every(v=>v===0)))&&
    knots.at(-1)[0]===rate[0]+rate[1];
}

export function spreadOffset({rate,knots},u,v){
  if(!(u>=0&&u<=1&&v>=0&&v<=1))throw RangeError("Invalid spread fractions");
  const s=rate[0]*u+rate[1]*v;
  for(let i=1;i<knots.length;i++){
    const a=knots[i-1],b=knots[i];
    if(s<=b[0]){
      const t=(s-a[0])/(b[0]-a[0]);
      return [1,2,3].map(k=>a[k]+(b[k]-a[k])*t);
    }
  }
  throw Error("Spread outside the display path");
}
