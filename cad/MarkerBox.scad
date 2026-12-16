// 六色画笔盒，OpenSCAD 2021.01+。数据为试制起点，单位 mm。
// 零件按使用方向建模，单件输出时底面均朝下。
// [输出选项]
part = "assembly"; // [assembly,detail,base,deck,ir,switch,clip_test,fit_test,bench_stand]
kind = "ir"; // [ir,switch]
slots = 6; // [2,6]
show_pens = true;
explode = 0; // [0:5:65]
// [实测带盖圆杆水彩笔]
length_pen = 145;     // 总长
diameter = 12;        // 离笔尾 5~55 处光滑圆杆的直径
cap_diameter = 15;    // 笔帽的最大包络
cap_length = 38;      // 从帽端量到直杆开始
// [首件试配]
clip_preload = 0.18;  // 单侧理论预紧量，试条 A=0.05 B=0.18 C=0.30
arm = 1.8;             // 弹臂厚度，PETG
optic_bore = 3.6;     // 3 mm 红外管的安装孔
flange_bore = 4.65;   // 红外管法兰入口
insert_bore = 3.8;    // INS-M3-4x4.2
// [装配与固定]
switch_axis = 9.4;    // 只用于装配示意，实物靠长孔调高，不能照搬
pitch = 100/3;        // 配套 30 灯/米的 WS2812B
base_h = 32;
deck_h = 4;           // SCW-SHCS-M3x8 穿板后进入热熔螺母 4
// [Hidden]
$fn=48;
eps=0.06;
w=slots*pitch+16; d=length_pen+33;
r=diameter/2; cr=cap_diameter/2;
bottom=16; axis=bottom+r; optic_z=axis-0.7;
tail=25; pod_y=28; rear=tail+length_pen-cap_length-10;
foot=3; pod_w=30.4; pod_d=50;
screw_clear=3.4;     // M3 普通间隙
function sx(i)=8+(i+0.5)*pitch;
function led_len()=slots*pitch;
assert(slots==2 || slots==6);
assert(diameter>=9 && diameter<=14, "仅支持 9~14 mm 圆杆。超出时需重做光学孔、弹臂和间距。");
assert(cap_diameter>=diameter && cap_diameter<=21 && cap_length>=12);
assert(length_pen-cap_length>=80, "笔杆直段太短，后托会撞到检测座");
assert(clip_preload>=0 && clip_preload<=0.35 && arm>=1.4 && arm<=2.2);
assert(switch_axis>=7.5 && switch_axis<=11.2);
assert(pitch>=33 && base_h>=27 && deck_h==4);
assert(d>147, "当前底座预留的走线口与支柱需要总长大于 114 mm");
assert(optic_bore>=3.35 && optic_bore<=3.9 && flange_bore>=4.4 && flange_bore<=4.9);
assert(part=="assembly"||part=="detail"||part=="base"||part=="deck"||part=="ir"||part=="switch"||
       part=="clip_test"||part=="fit_test"||part=="bench_stand");
assert(kind=="ir" || kind=="switch");

module box(x,y,z,dx,dy,dz) { translate([x,y,z]) cube([dx,dy,dz]); }
module vert(x,y,z,diam,h){translate([x,y,z])cylinder(d=diam,h=h);}
module tubeX(x,y,z,diam,l) { translate([x,y,z])rotate([0,90,0])cylinder(d=diam,h=l); }
module tubeY(x,y,z,diam,l) { translate([x,y,z])rotate([-90,0,0])cylinder(d=diam,h=l); }
module slab(W,D,H,R){
  hull()for(x=[R,W-R],y=[R,D-R])vert(x,y,0,2*R,H);
}
module posts(){
  for(x=[5.5,w-5.5],y=[26,d/2,d-7])translate([x,y,0])children();
}
module pod_mounts(){
  // SCW-SHCS-M3x12 from above. Under deck: WSH-FLT-M3 then NUT-HEX-M3.
  for(p=[[-10.4,11.3],[10.4,45.8]])translate(p)children();
}
module insert_hole(h){
  // Ø3.8 pilot × 5, 0.4 × 45° lead-in. INS-M3-4x4.2.
  vert(0,0,h-5,insert_bore,5+eps);
  translate([0,0,h-0.4])cylinder(h=0.4+eps,d1=insert_bore,d2=insert_bore+0.8+2*eps);
}
module base(){
  difference(){
    union(){
      difference(){
        slab(w,d,base_h,6);
        translate([2.4,2.4,2.4])slab(w-4.8,d-4.8,base_h+eps,3.6);
      }
      posts()vert(0,0,1.9,8.6,base_h-1.9);
      // Keep the middle support clear of the underside M3 washers at Y=73.8
      // even when using short pens that place the midpoint in the fastener row.
      if(slots==6)vert(w/2,max(d/2,86),2,9,base_h-2);
    }
    posts()insert_hole(base_h);
    // Open at the rim so a preassembled USB lead drops into the notch.
    box(-1,d-49,base_h-13,5,20,14);
    // Right-hand sound grille, vertical slots.
    for(j=[0:5])box(w-4,d-54+j*4,9,6,2.1,13);
    // Cable tie holes for strain relief, just inside the cable notch.
    for(y=[d-45,d-33])box(12,y,-1,4,2.6,5);
  }
}
module saddle(y,thick,start=0){
  q=r+0.35;
  difference(){
    box(-q-2.6,y,start-eps,2*(q+2.6),thick,bottom+q+0.4-start+eps);
    // Circumscribed facets keep the barrel tangent at z=16 without cutting into it.
    translate([0,y-eps,bottom+q])rotate([-90,0,0])rotate([0,0,180/$fn])
      cylinder(r=q/cos(180/$fn),h=thick+2*eps);
    box(-q,y-eps,bottom+q,2*q,thick+2*eps,2);
  }
}
module lane_openings(kind){
  if(kind=="ir"){
    // Lead pairs bend down behind each diode. Adjacent slots have separate bores.
    for(s=[-1,1])scale([s,1,1])box(r+4.35,18,-2,15.55-r-4.35,12,10);
  }else{
    box(-2.6,12.5,-2,5.2,20,10);
  }
}
module harness_opening(t) {
  // A factory-crimped plug stays below the pod. Feed the loose ends up through the
  // pod before soldering. The panel has a single joined opening so the finished
  // harness can move from the two-lane bench plate to the six-lane case intact.
  if(t=="ir"){
    lane_openings(t);
    box(-12,16,-2,24,17,10);
  }else{
    lane_openings(t);
    box(-6,16,-2,12,14,10);
  }
}
module deck(t){
  difference(){
    union(){
      slab(w,d,deck_h,6);
      for(i=[0:slots-1])translate([sx(i),0,deck_h]){
        saddle(rear-2.5,5);
        // Hard end stops, cap to back, tail against the front stop.
        box(-r-2,tail-3,-eps,diameter+4,3,axis+eps);
        box(-cr-1,tail+length_pen+2,-eps,cap_diameter+2,3,axis+eps);
      }
    }
    // LED tape on the top face; 3 conductors enter at the left, DIN first.
    box(7,5.4,deck_h-1.2,led_len()+2,12.2,1.2+eps);
    box(3.4,5.6,-1,9,11.8,deck_h+2);
    posts()vert(0,0,-1,screw_clear,deck_h+2);
    for(i=[0:slots-1])translate([sx(i),pod_y,0]){
      pod_mounts()vert(0,0,-1,screw_clear,deck_h+2);
      harness_opening(t);
    }
  }
}
module footplate(t){
  difference(){
    translate([-pod_w/2,0,0])slab(pod_w,pod_d,foot,2.3);
    pod_mounts()vert(0,0,-1,screw_clear,foot+2);
    lane_openings(t);
  }
}
module optical_post(){
  // +X side. Nose faces -X. The outer face is recessed for the 4 mm flange.
  // Mount before bolting the pod down, then route the leads through both windows.
  difference(){
    box(r+0.6,18,foot-eps,6.4,12,optic_z+4.6-foot+eps);
    // Shoulder starts over solid plastic. A 45 degree relief avoids a floating lip.
    hull(){
      box(r+4.24,17.9,foot-0.3,4.0,12.2,0.31);
      box(r+7.1,17.9,foot+2.86,1.1,12.2,0.02);
    }
    tubeX(r+0.5,24,optic_z,2.2,7.3);
    tubeX(r+1.35,24,optic_z,optic_bore,6.2);
    tubeX(r+5.4,24,optic_z,flange_bore,2.1);
    // Outer rear channel goes all the way down for the pre-bent wires.
    box(r+5.98,19,foot-0.2,2.1,10,optic_z-foot+0.2);
  }
}
module arm_one(pre){
  // Extrude a spring profile along Y. The curved barrel spreads the two fingers.
  a=r+0.42; b=0.8660254*r-pre; z=axis+r/2;
  translate([0,37,0])rotate([90,0,0])linear_extrude(5.4)
    polygon([[a,foot-eps],[a,axis+0.1],[b,z],[a+0.4,z+2.4],
             [a+arm,z+2.4],[a+arm,foot-eps]]);
}
module jaws(pre){ for(s=[-1,1])scale([s,1,1])arm_one(pre); }
module switch_bracket(){
  // D2F-01FL. Mounting axes 6.5 mm apart, height slots 7.5..11.2.
  // SCW-SHCS-M2x12, WSH-FLT-M2, NUT-HEX-M2. Fit on the bench while sides are open.
  difference(){
    box(-5.9,14,foot-eps,3,17,11.0+eps);
    for(y=[19.75,26.25])hull()for(z=[7.5,11.2])tubeX(-6.1,y,z,2.4,3.5);
  }
}
module pod(t){
  union(){
    footplate(t);
    for(y=[2,38.5])saddle(y,4,foot);
    if(t=="ir")for(s=[-1,1])scale([s,1,1])optical_post();
    if(t=="switch"){switch_bracket();jaws(clip_preload);}
  }
}
// Three variants left-to-right. The number of edge holes identifies A, B, C.
module clip_samples(){
  for(j=[0:2])translate([15+j*30,-25,0]){
    difference(){
      box(-15,21,0,30,20,foot);
      for(k=[0:j])vert(-10+k*4,23.5,-1,2,foot+2);
    }
    jaws([0.05,0.18,0.30][j]);
    saddle(26,4,foot);
  }
}
module fit_samples(){
  difference(){
    slab(53,18,7,2);
    translate([8,9,0])insert_hole(7);
    vert(18,9,-1,screw_clear,9);
    vert(27,9,-1,2.4,9);
    vert(37,9,-1,optic_bore,9);
    vert(46,9,-1,flange_bore,9);
  }
  // Test the real horizontal bore as well, not just a vertical test hole.
  translate([61-r, -15,0]) {
    box(r+0.6,18,0,6.4,12,foot);
    optical_post();
  }
}
module stand(){
  // Reusable transverse trestle for an open two-slot test. Two per test deck.
  difference(){
    slab(w,15,20,2);
    box(8,-1,-1,w-16,17,17);
  }
}
module devices(t){
  if(t=="ir"){
    for(s=[-1,1])scale([s,1,1]){
      color(s==1?"#495366":"#8EBCD5")tubeX(r+1.35,24,optic_z,3,4.05);
      color("#7699A4")tubeX(r+5.4,24,optic_z,4,1.15);
      for(yp=[22.73,25.27]) color("silver"){
        tubeX(r+6.55,yp,optic_z,.5,1);
        vert(r+7.5,yp,0,.5,optic_z+.18);
      }
    }
  }else{
    color("#485266")box(-2.9,16.6,switch_axis-1.5,5.8,12.8,6.5);
    color("silver")for(y=[19.75,26.25]){
      tubeX(-6.2,y,switch_axis,2,12);
      tubeX(-8.2,y,switch_axis,3.8,2);
      tubeX(-6.2,y,switch_axis,5,0.3);
      translate([2.9,y,switch_axis])rotate([0,90,0])cylinder(d=4.62,h=1.6,$fn=6);
    }
    color("silver")for(y=[17.92,23,28.08])box(-.2,y-.5,switch_axis-5,.4,1,3.5);
    color("silver")hull(){
      box(-1.5,17.3,switch_axis+5,3,.4,.3);
      box(-1.5,30,bottom-.3,3,.4,.3);
    }
  }
}
module preview(){
  palette=["#de5147","#ff9052","#f1bf36","#24a580","#3b76bc","#815bb2"];
  color("#43516A")base();
  translate([0,0,base_h+explode]){
    color("#e3e2d8")deck(kind);
    color("#606570")box(8,6.5,deck_h-1.2,led_len(),10,0.55);
    for(i=[0:slots-1])translate([sx(i),0,deck_h]){
      color(palette[i])box(-2.5,9,-.65,5,5,1.6);
      translate([0,pod_y,explode*.45]){
        color(kind=="ir"?"#424751":"#4d8e93")pod(kind);
        devices(kind);
      }
      if(show_pens)translate([0,0,explode*.85]){
        color("#faf6ec")tubeY(0,tail,axis,diameter,length_pen-cap_length);
        color(palette[i])tubeY(0,tail+length_pen-cap_length,axis,cap_diameter,cap_length);
      }
    }
  }
}
if(part=="assembly")preview();
if(part=="detail"){
  color(kind=="ir"?"#506273":"#4d8e93")pod(kind);
  devices(kind);
  if(kind=="ir")color("#ed6b3c")tubeX(-r-1.35,24,optic_z,0.65,diameter+2.7);
}
if(part=="base")base();
if(part=="deck")deck(kind);
if(part=="ir")pod("ir");
if(part=="switch")pod("switch");
if(part=="clip_test")clip_samples();
if(part=="fit_test")fit_samples();
if(part=="bench_stand")translate([0,15,20])rotate([180,0,0])stand();
