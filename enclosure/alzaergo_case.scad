// Enclosure for the AlzaErgo ET1 Home Assistant adapter
// (ESP32 dev board + TXS0108E on a 50x70 mm perfboard, RJ45 breakout next to it)
//
// Render:  part = "base" | "lid" | "both" (print layout) | "assembly" (preview)
// All dimensions in mm. Measure your parts and adjust the PARAMETERS section
// before printing - RJ45 breakout boards differ a lot between sellers.

part = "both";

/* [Perfboard with ESP32 + level shifter] */
board_l = 70;          // perfboard length (X)
board_w = 50;          // perfboard width (Y)
board_t = 1.6;         // perfboard thickness
board_clear = 0.4;     // play around the board
support_h = 4;         // space below the perfboard (solder joints)
// height of everything on top of the perfboard
// (socket strip 8.5 + ESP32 board 1.6 + parts 4 + air)
stack_h = 18;

/* [USB opening for flashing (ESP32 USB socket faces the -X wall)] */
usb_enabled = true;
usb_y = 25;            // centre of the USB socket, measured from the board edge (Y)
usb_z = 11.5;          // centre of the USB socket above the top side of the perfboard
                       // (socket strip 8.5 + ESP32 board 1.6 + half socket 1.4)
usb_w = 13;            // opening width (plug housing)
usb_h = 9;             // opening height

/* [RJ45 bay] */
bay_l = 38;            // length of the bay for the RJ45 breakout board (X)
rj45_w = 16.6;         // opening for the jack: width
rj45_h = 14.2;         // opening for the jack: height
rj45_y = 16;           // centre of the jack from the inner wall (Y)
rj45_z = 2.0;          // lower edge of the jack opening above the floor
cable_d = 6.5;         // diameter of the patch cable that goes to the control box
cable_y = 40;          // centre of the cable notch from the inner wall (Y)

/* [Shell] */
wall = 2.0;
floor_t = 2.0;
lid_t = 2.0;
lip_h = 3.0;           // lip of the lid that reaches into the base
lip_clear = 0.25;      // play between lip and wall
corner_r = 3;
screw_d = 2.6;         // hole for self tapping M3 screw in the posts
screw_clear_d = 3.4;   // hole in the lid
screw_head_d = 6.2;
vents = true;
mount_ears = true;     // ears for screwing the box under the desk top
ear_hole_d = 4.5;

/* [Hidden] */
$fn = 48;
eps = 0.01;
rib_t = 1.6;
in_l = board_l + board_clear + rib_t + bay_l;   // inner cavity X
in_w = board_w + board_clear;                   // inner cavity Y
in_h = support_h + board_t + stack_h;           // inner cavity Z
out_l = in_l + 2 * wall;
out_w = in_w + 2 * wall;
post = 7;                                       // screw post size
bay_x0 = board_l + board_clear + rib_t;         // start of RJ45 bay
usb_zc = support_h + board_t + usb_z;           // USB centre above floor

module rounded_box(l, w, h, r) {
  hull() for (x = [r, l - r], y = [r, w - r]) translate([x, y, 0]) cylinder(r = r, h = h);
}

module post_positions() {
  // two screw posts in the corners of the RJ45 bay
  for (y = [0, in_w - post]) translate([in_l - post, y, 0]) children();
}

module ears() {
  ear_l = 16; ear_w = 12;
  for (side = [0, 1])
    translate([out_l / 2 - wall, side ? in_w + wall : -wall, -floor_t])
      mirror([0, side ? 0 : 1, 0])
        difference() {
          hull() {
            translate([-ear_l / 2, -eps, 0]) cube([ear_l, eps, 3]);
            translate([0, ear_w - ear_l / 2, 0]) cylinder(d = ear_l, h = 3);
          }
          translate([0, ear_w - ear_l / 2, -1]) cylinder(d = ear_hole_d, h = 5);
        }
}

module base() {
  difference() {
    union() {
      translate([-wall, -wall, -floor_t]) rounded_box(out_l, out_w, in_h + floor_t, corner_r);
      if (mount_ears) ears();
    }
    // cavity
    cube([in_l, in_w, in_h + eps]);
    // USB opening (-X wall)
    if (usb_enabled)
      translate([-wall - eps, usb_y + board_clear / 2 - usb_w / 2, usb_zc - usb_h / 2])
        cube([wall + 2 * eps, usb_w, usb_h]);
    // RJ45 jack opening (+X wall)
    translate([in_l - eps, rj45_y - rj45_w / 2, rj45_z]) cube([wall + 2 * eps, rj45_w, rj45_h]);
    // cable notch (+X wall), open to the top so the cable can be laid in
    translate([in_l - eps, cable_y, in_h - cable_d / 2 - 1.5]) {
      rotate([0, 90, 0]) cylinder(d = cable_d, h = wall + 2 * eps);
      translate([0, -cable_d / 2, 0]) cube([wall + 2 * eps, cable_d, cable_d]);
    }
    // two slots in the floor for a cable tie (strain relief)
    for (dy = [-5, 5]) translate([in_l - 12, cable_y + dy - 0.9, -floor_t - eps]) cube([3.5, 1.8, floor_t + 2 * eps]);
  }
  // supports under the perfboard corners
  for (x = [0, board_l + board_clear - 5], y = [0, in_w - 5]) translate([x, y, 0]) cube([5, 5, support_h]);
  // rib that keeps the perfboard in place (with a gap for the wires)
  for (y = [0, in_w - 12]) translate([board_l + board_clear, y, 0]) cube([rib_t, 12, support_h + board_t + 2]);
  // screw posts
  post_positions() difference() {
    cube([post, post, in_h - lip_h - 0.2]);
    translate([post / 2, post / 2, in_h - lip_h - 12]) cylinder(d = screw_d, h = 13);
  }
}

module lid() {
  difference() {
    union() {
      translate([-wall, -wall, 0]) rounded_box(out_l, out_w, lid_t, corner_r);
      // lip
      translate([0, 0, -lip_h]) difference() {
        translate([lip_clear, lip_clear, 0]) cube([in_l - 2 * lip_clear, in_w - 2 * lip_clear, lip_h]);
        translate([lip_clear + 1.6, lip_clear + 1.6, -eps]) cube([in_l - 2 * lip_clear - 3.2, in_w - 2 * lip_clear - 3.2, lip_h + 2 * eps]);
        // keep the wall openings free
        translate([in_l - 4, cable_y - cable_d / 2 - 0.5, -eps]) cube([5, cable_d + 1, lip_h + 2 * eps]);
        if (usb_enabled && usb_zc + usb_h / 2 > in_h - lip_h)
          translate([-1, usb_y - usb_w / 2 - 0.5, -eps]) cube([5, usb_w + 1, lip_h + 2 * eps]);
      }
      // solid blocks above the screw posts
      post_positions() translate([-0.3 + lip_clear, lip_clear, -lip_h]) cube([post + 0.3 - 2 * lip_clear, post - lip_clear, lip_h]);
      // tongue that closes the cable notch above the cable
      translate([in_l - eps, cable_y - cable_d / 2 + 0.3, -1.5]) cube([wall, cable_d - 0.6, 1.5 + eps]);
      // pins that hold the perfboard down (free corners at the USB side)
      for (y = [2.5, in_w - 2.5]) translate([8, y, -(stack_h - 0.3)]) cylinder(d = 3.5, h = stack_h - 0.3);
    }
    // screw holes
    post_positions() translate([post / 2, post / 2, -lip_h - eps]) {
      cylinder(d = screw_clear_d, h = lip_h + lid_t + 2 * eps);
      translate([0, 0, lip_h + lid_t - 1.2]) cylinder(d = screw_head_d, h = 1.3);
    }
    // vents above the ESP32
    if (vents)
      for (i = [0 : 5]) translate([14 + i * 7, in_w / 2 - 12, -eps]) hull() {
        cylinder(d = 2, h = lid_t + 2 * eps);
        translate([0, 24, 0]) cylinder(d = 2, h = lid_t + 2 * eps);
      }
  }
}

if (part == "base") base();
else if (part == "lid") rotate([180, 0, 0]) lid();
else if (part == "assembly") {
  color("lightgray") base();
  color("orange", 0.6) translate([0, 0, in_h + 6]) lid();
  // perfboard dummy
  color("green") translate([board_clear / 2, board_clear / 2, support_h]) cube([board_l, board_w, board_t]);
} else {
  base();
  translate([0, out_w + 28 + in_w, lid_t - floor_t]) rotate([180, 0, 0]) lid();
}
