/* AIV simulation only. Browser storage is NOT a security boundary.
   TODO — move to secure server. Never connect this demo to vehicle actuators.
   [ADMIN RESET VIA SECURE SERVER — NOT IN THIS FILE]
   Private Secure Connection Only — Public Broker NOT Allowed. */
window.AIV = (() => {
 const stateKey="aiv_unified_sim_v2", sessionKey="aiv_session_v2", pinKey="aiv_pin_v2:";
 const initial={engine:"OFF",power:"OFF",doors:"LOCKED",ac:"OFF",gear:"P",brake:"ON",speed:0,throttle:0,estop:false,transmission:"AUTO",room:"pullxz_car_demo1"};
 const read=()=>{try{return {...initial,...JSON.parse(localStorage.getItem(stateKey)||"{}")}}catch(e){return {...initial}}};
 const write=(patch)=>{const s={...read(),...patch};localStorage.setItem(stateKey,JSON.stringify(s));return s};
 const unlocked=(room)=>sessionStorage.getItem(sessionKey)===room;
 const lock=()=>sessionStorage.removeItem(sessionKey);
 const hash=async(pin,salt)=>{const enc=new TextEncoder();const key=await crypto.subtle.importKey("raw",enc.encode(pin),"PBKDF2",false,["deriveBits"]);const bits=await crypto.subtle.deriveBits({name:"PBKDF2",salt:enc.encode(salt),iterations:150000,hash:"SHA-256"},key,256);return Array.from(new Uint8Array(bits),b=>b.toString(16).padStart(2,"0")).join("")};
 // Public demo verifier only (demo PIN 1234). Never use for a real vehicle.
 const demo={salt:"aiv-demo-v2",hash:"1328930c9dcf534fc7bd00d4252bf4d8d7733d3d48a4f3b403d96658209dbe1c"};
 const record=room=>{const raw=localStorage.getItem(pinKey+room);return raw?JSON.parse(raw):(room==="pullxz_car_demo1"?demo:null)};
 const has=room=>!!record(room);
 const set=async(room,pin)=>{if(!/^\d{4,6}$/.test(pin))throw Error("PIN must be 4–6 digits");const salt=Array.from(crypto.getRandomValues(new Uint8Array(16)),b=>b.toString(16).padStart(2,"0")).join("");localStorage.setItem(pinKey+room,JSON.stringify({salt,hash:await hash(pin,salt)}));lock()};
 const verify=async(room,pin)=>{try{const p=record(room);return !!p && (await hash(pin,p.salt))===p.hash}catch(e){return false}};
 const unlock=async(room,pin)=>{if(!await verify(room,pin))return false;sessionStorage.setItem(sessionKey,room);return true};
 
 const profileKey="aiv_shared_profile_v1";
 const getProfile=()=>{try{return JSON.parse(localStorage.getItem(profileKey)||"null")}catch(e){return null}};
 const saveProfile=(name,room)=>{localStorage.setItem(profileKey,JSON.stringify({name,room}));write({room,driverName:name});};
 // A renamed simulation ID retains its PIN only after authorization.
 const renameRoom=(oldRoom,newRoom)=>{
   if(oldRoom===newRoom)return;
   if(!unlocked(oldRoom))throw Error("Unlock AIV before changing Car ID.");
   if(has(newRoom))throw Error("Car ID already has a PIN. Use Assistant Setup to switch cars.");
   const p=record(oldRoom); if(!p)throw Error("No PIN found.");
   localStorage.setItem(pinKey+newRoom,JSON.stringify(p));
   localStorage.removeItem(pinKey+oldRoom);
   sessionStorage.setItem(sessionKey,newRoom);
 };
 return {read,write,unlocked,lock,has,set,verify,unlock,getProfile,saveProfile,renameRoom};
})();