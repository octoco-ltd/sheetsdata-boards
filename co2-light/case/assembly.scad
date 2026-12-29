// Inspection view of the four print meshes, in the STEP assembly coordinates (mm).
// Set separation to 0 for the assembled view. The PCB and fasteners are omitted.
separation = 0;
show_feet = true;
foot_height = 3.4;  // installed height including the part inside the recess
recess = 0.4;
clearance = foot_height - recess;
assert(!show_feet || clearance >= 3, "Leave at least 3 mm below the sensor vents");

module top_down(top, level) {
    translate([0, 0, top + level * separation]) rotate([180, 0, 0]) children();
}

color("#e5d6bd") translate([0, 0, 3]) import("base.stl");
color("#77a9ac") top_down(23.8, 2) import("body.stl");
color("#ffd373") top_down(23.8, 1) import("light-ring.stl");
color("#faf6eb") top_down(23.6, 3) import("lid.stl");

// Reference feet only. Seat them against the pocket floor at z = 3.4.
if (show_feet)
    color("#354359") for (angle = [0:90:270])
        rotate([0, 0, angle]) translate([26.5, 0, 3 - clearance])
            cylinder(d = 10, h = foot_height, $fn = 80);
