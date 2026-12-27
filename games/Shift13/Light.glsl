// d[9] = flashlight, elapsed seconds, threat, powered lift
// d[8].yzw = states of three junction boxes
vec3 c=vec3(.002,.005,.006);
if(k>=0){
 vec3 p=ro+rd*depth;
 vec3 albedo=hdr[index+count*2].yzw;
 float glow=d[k+6].x,kind=d[k+5].w;
 float time=d[9].y;
 vec3 seed=fract(floor(p*107.)*vec3(.1031,.1030,.0973));
 seed+=dot(seed,seed.yzx+33.33);
 float grain=fract((seed.x+seed.y)*seed.z);
 vec2 coord=abs(N.y)>.9?p.xz:vec2(abs(N.z)>.9?p.x:p.z,p.y);
 vec2 tile=fract((coord+.7)/1.4);
 float seam=min(min(tile.x,1.-tile.x),min(tile.y,1.-tile.y));
 float stain=sin(p.x*3.+p.z*6.+sin(p.y*3.))*sin(p.z*2.+p.y*5.+sin(13.*p.x))*sin(8.*p.y+3.*p.z);
 if(kind<.05){
 albedo*=.77+grain*.36+stain*.14;
 albedo*=mix(.45,1.,smoothstep(.0,.012,seam));
 if(abs(N.y)<.2){
 if(p.y<1.17)albedo*=vec3(.35,.68,.62);
 if(p.y>1.17&&p.y<1.23)albedo=vec3(.68,.42,.18);
 if(p.y<.14||p.y>2.91)albedo*=.36;
 float bolt=length(min(tile,1.-tile)-.055);
 if(bolt<.013)albedo*=.25;
 }
 if(N.y>.9){
 vec2 lanes=abs(fract((p.xz+1.4)/2.8)-.5);
 float line=min(abs(lanes.x-.34),abs(lanes.y-.34));
 if(line<.009&&grain>.25)albedo=vec3(.62,.44,.2);
 albedo*=.72;
 }
 if(N.y<-.9){
 vec2 vents=abs(fract(p.xz/2.8+.5)-.5);
 if(vents.x<.18&&vents.y<.085){
 albedo=vec3(.76,.97,1.);glow=1.6;
 }else if(vents.x>.38&&vents.x<.46)albedo*=.32;
 }
 }
 float aspect=float(size.x)/float(size.y);
 float r=length(uv*vec2(aspect,1.));
 float beam=(.68*(1.-smoothstep(.24,.79,r))+.32*(1.-smoothstep(.05,.4,r)))*d[9].x;
 vec3 ambient=vec3(.039,.081,.093)*(.58+.42*max(N.y,0.));
 float lamp=.8+.09*sin(time*3.)+.11*sin(time*6.+p.z*.1);
 float pool=exp(-.39*dot(p.xz-round(p.xz/2.8)*2.8,p.xz-round(p.xz/2.8)*2.8));
 ambient+=vec3(.075,.16,.17)*pool*lamp*(.4+.6*max(N.y,0.));
 vec3 red=mix(vec3(1.,.04,.012),vec3(.02,1.,.38),d[9].w);
 vec3 delta=p-vec3(14,2.4,26.35);
 ambient+=red*1.7/(1.+dot(delta,delta)*2.);
 for(int i=0;i<3;i++){
 vec3 loc=i==0?vec3(14,1.,14):i==1?vec3(2.8,1.,19.6):vec3(25.2,1.,2.8);
 vec3 u=p-loc;ambient+=vec3(1.,.39,.035)*d[8][i+1]*1.45/(1.+dot(u,u)*3.);
 }
 float diffuse=max(.12,dot(N,-rd));
 vec3 torch=vec3(1.,.88,.69)*beam*diffuse*3.6/(1.+.22*depth*depth);
 c=albedo*albedo*(ambient+torch)+albedo*glow;
 if(N.y>.95)c+=vec3(.018,.035,.041)*pow(1.-diffuse,4.);
 c=mix(c,vec3(.006,.014,.017),smoothstep(4.,19.,depth)*.82);
 c*=1.-.53*smoothstep(.35,1.6,r);
 c+=vec3(.095,.003,.001)*d[9].z*smoothstep(.38,1.28,r);
}
hdr[index]=vec4(c,depth);
#endif
#endif
}
