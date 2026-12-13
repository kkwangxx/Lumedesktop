import {t} from './localization.js';
export function validShortcut(code) {
  if(!Number.isSafeInteger(code)||code<1||code>4095)return false;
  const vk=code%256,mods=Math.floor(code/256);
  const key=[8,9,13,19,20,32,44,45,46,144,145,226].includes(vk)||
    (vk>=33&&vk<=40)||(vk>=48&&vk<=57)||(vk>=65&&vk<=90)||
    (vk>=96&&vk<=135)||(vk>=186&&vk<=192)||(vk>=219&&vk<=222);
  return key&&!((vk===9&&(mods&9))||(vk===46&&(mods&3)===3)||(vk===76&&(mods&8)));
}

const stableKeyCodes={Backspace:8,Tab:9,Enter:13,NumpadEnter:13,Pause:19,CapsLock:20,Space:32,
  PageUp:33,PageDown:34,End:35,Home:36,ArrowLeft:37,ArrowUp:38,ArrowRight:39,ArrowDown:40,
  PrintScreen:44,Insert:45,Delete:46,NumLock:144,ScrollLock:145,
  NumpadMultiply:106,NumpadAdd:107,NumpadComma:108,NumpadSubtract:109,NumpadDecimal:110,NumpadDivide:111};
const asciiKeyCodes={' ':32,';':186,':':186,'=':187,'+':187,',':188,'<':188,'-':189,'_':189,
  '.':190,'>':190,'/':191,'?':191,'`':192,'~':192,'[':219,'{':219,'\\':220,'|':220,
  ']':221,'}':221,"'":222,'"':222};

function virtualKey(event) {
  // WebView keyCode carries the layout-resolved Windows VK; code is a physical position.
  if(Number.isInteger(event.keyCode)&&event.keyCode>0&&event.keyCode<=255)return event.keyCode;
  if(typeof event.key==='string'&&/^[a-z0-9]$/i.test(event.key))return event.key.toUpperCase().charCodeAt(0);
  if(Object.hasOwn(asciiKeyCodes,event.key))return asciiKeyCodes[event.key];
  if(Object.hasOwn(stableKeyCodes,event.key))return stableKeyCodes[event.key];
  if(Object.hasOwn(stableKeyCodes,event.code))return stableKeyCodes[event.code];
  if(/^Numpad[0-9]$/.test(event.code))return 96+Number(event.code.at(-1));
  if(/^F(?:[1-9]|1[0-9]|2[0-4])$/.test(event.code))return 111+Number(event.code.slice(1));
  return null;
}

const invalidKeyEvent=event=>event.isComposing||[229,231].includes(event.keyCode)||
  ['Escape','Process','Unidentified','Dead'].includes(event.key);
export function shortcutFromEvent(event) {
  if(invalidKeyEvent(event)||event.repeat)return null;
  const vk=virtualKey(event);
  if(vk===null)return null;
  const mods=(event.altKey?1:0)+(event.ctrlKey?2:0)+(event.shiftKey?4:0)+(event.metaKey?8:0);
  const code=vk+mods*256;
  return validShortcut(code)?code:null;
}

export function shortcutLabel(code) {
  const vk=code%256,mods=Math.floor(code/256);
  const labels={8:'Backspace',9:'Tab',13:'Enter',19:'Pause',20:'Caps Lock',32:t('空格','Space'),
    33:'Page Up',34:'Page Down',35:'End',36:'Home',37:'Left',38:'Up',39:'Right',40:'Down',
    44:'Print Screen',45:'Insert',46:'Delete',144:'Num Lock',145:'Scroll Lock',
    106:'Num *',107:'Num +',108:'Num ,',109:'Num -',110:'Num .',111:'Num /',
    186:';',187:'=',188:',',189:'-',190:'.',191:'/',192:'`',219:'[',220:'\\',221:']',222:"'",226:'\\'};
  const key=labels[vk]||((vk>=48&&vk<=57)||(vk>=65&&vk<=90)?String.fromCharCode(vk):
    vk>=96&&vk<=105?`Num ${vk-96}`:vk>=112&&vk<=135?`F${vk-111}`:'');
  return [mods&2?'Ctrl':'',mods&1?'Alt':'',mods&4?'Shift':'',mods&8?'Win':'',key].filter(Boolean).join(' + ');
}
