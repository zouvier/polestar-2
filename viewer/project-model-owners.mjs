// Catalogue details subsumed by an assembled surface. Each link denotes the
// enclosing display part, never an independent mesh or an interchangeable part.
// The original ID, assembly, side and motion remain on the catalogue entry.
const shared=[
  [/^front-bumper-front-flank-sensor-ring-([lr])$/, "front-bumper-front-flank-sensor-face-$1"],
  [/^front-bumper-projector-cutoff-([lr])$/, "front-bumper-fog-projector-$1"],
  [/^front-bumper-(?:lower|upper)-(?:fog-vane|vane-edge)-([lr])$/, "front-bumper-air-curtain-ribs-$1"],
  [/^front-bumper-corner-sensor(?:-ring)?-([lr])$/, "front-bumper-corner-optic-surround-$1"],
  [/^front-bumper-intake-louvre-3$/, "front-bumper-intake-louvre-2"],
  [/^rear-bumper-rear-(flank|inboard|outboard)-sensor-ring-([lr])$/, "rear-bumper-rear-$1-sensor-face-$2"],
  [/^rear-bumper-valance-seam-rail$/, "cladding-lower-rear-valance"],
  [/^rear-bumper-(?:plate-light-.+|hatch-camera|rear-camera-.+)$/, "rear-bumper-plate-carrier"],
  [/^rear-bumper-rear-tow-eye-cap-r$/, "panels-rear-bumper-cover"],
  [/^door-frames-(front|rear)-door-(?:sash-closing-plate|sash-inner-garnish|(?:forward|aft)-sash-foot)-([lr])$/, "door-frames-$1-door-sash-outer-pressing-$2"],
  [/^door-frames-(front|rear)-door-waist-(?:outer-pressing|closing-plate)-([lr])$/, "door-frames-$1-door-belt-moulding-$2"],
  [/^door-frames-(front|rear)-door-header-reveal-strip-([lr])$/, "door-frames-$1-door-upper-moulding-$2"],
  [/^greenhouse-upper-sensor-cluster$/, "greenhouse-windscreen"],
  [/^greenhouse-rear-glass-heater-track-\d+$/, "greenhouse-heated-rear-glass"],
  [/^glazing-seals-(.+)-seal$/, "glazing-seals-$1-frit"],
  [/^cowl-hardware-wiper-(?:arm-.+|pivot|washer-jet)-([lr])$/, "cowl-hardware-wiper-arm-$1"],
  [/^cowl-hardware-wiper-blade-.+-([lr])$/, "cowl-hardware-wiper-blade-rail-$1"],
  [/^tail-lamps-liftback-high-stop-.+$/, "tail-lamps-liftback-light-bar"],
  [/^tail-lamps-(?:outer-tail-lamp-carrier|tail-pod-edge|inboard-lamp-return)-([lr])$/, "tail-lamps-outer-tail-lamp-cover-$1"],
  [/^tail-lamps-reverse-edge-(\d)-([lr])$/, "tail-lamps-reverse-reflector-$1-$2"],
  [/^tail-lamps-reverse-flutes-(\d)-([lr])$/, "tail-lamps-reverse-reflector-$1-$2"],
  [/^tail-lamps-reverse-flutes-([lr])$/, "tail-lamps-reverse-reflector-1-$1"],
  [/^tail-lamps-brake-cell-(\d)-([lr])$/, "tail-lamps-brake-prism-$1-$2"],
  [/^tail-lamps-side-guide-reflection-([lr])$/, "tail-lamps-side-guide-vein-$1"],
  [/^tail-lamps-liftback-light-(?:return|edge)-([lr])$/, "tail-lamps-liftback-upper-light-$1"],
  [/^body-roof-antenna-gasket$/, "body-roof-antenna"],
  [/^mirrors-(?:mirror-(?:rotor-sleeve|fold-drive|bearing-cap|drive-cradle|drive-case))-([lr])$/, "mirrors-lower-shroud-$1"],
  [/^mirrors-mirror-blind-spot-window-([lr])$/, "mirrors-reflector-$1"],
  [/^mirrors-(?:mirror-(?:pad|spring-catch|paired-access-plug|round-access-plug|loom-grommet|camera-insert|camera-lock|camera-ferrule|lower-cover|swivel|journal)|underside-(?:bezel|optic))-([lr])$/, "mirrors-pedestal-$1"],
  [/^headlights-headlamp-carrier-([lr])$/, "headlights-lower-lamp-housing-$1"],
  [/^headlights-led-comb-([lr])$/, "headlights-daytime-light-guide-$1"],
  [/^headlights-(?:(?:upper|lower)-(?:amber-reflector|marker-prisms)|marker-blade)-([lr])$/, "headlights-amber-marker-bezel-$1"],
  [/^headlights-low-beam-shutter-([lr])$/, "headlights-low-beam-aperture-$1"],
  [/^headlights-(?:lens-catchlight|projector-rim)-([lr])$/, "headlights-projector-eye-$1"],
  [/^headlights-reflector-foot(?:-ribs)?-([lr])$/, "headlights-reflector-shoe-$1"],
  [/^headlights-led-cell-5-(?:reflector|lens)-([lr])$/, "headlights-upper-optic-tray-$1"],
  [/^smartzone-shield-cassette$/, "smartzone-lower-shield-surround"]
];

// Call only for records with neither retained geometry nor a bound surface.
export function sharedOwner(id){
  for(const [pattern,target] of shared)if(pattern.test(id))return id.replace(pattern,target);
  throw Error("No project surface for "+id);
}
