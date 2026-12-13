const exact = (value, keys) => value !== null && typeof value === "object" &&
  !Array.isArray(value) && keys.length === Object.keys(value).length &&
  keys.every((key) => Object.hasOwn(value, key));
const integer = (value) => Number.isSafeInteger(value) && value >= 0;
const text = (value, max) => typeof value === "string" && value.length <= max &&
  !/[\u0000-\u001f\u007f-\u009f]/u.test(value) &&
  ![...value].some((character) => /^[\ud800-\udfff]$/u.test(character));
const errorCode = (value) => typeof value === "string" && /^[a-z0-9-]{0,64}$/.test(value);
export function validApplicationSettingsCommand(action, fields) {
  if (action==="removeGame") return exact(fields,["value"]) && integer(fields.value) && fields.value<16;
  if (["interfaceScale","previewInterfaceScale"].includes(action))
    return exact(fields,["value"]) && Number.isInteger(fields.value) && fields.value>=50 && fields.value<=75;
  if (action === "language")
    return exact(fields, ["value"]) && ["zh-CN", "zh-TW", "en"].includes(fields.value);
  if (action === "uiTheme")
    return exact(fields, ["value"]) && ["dark-violet", "light-blue"].includes(fields.value);
  if (action === "autostart")
    return exact(fields, ["value"]) && typeof fields.value === "boolean";
  return ["snapshot","chooseDataDirectory","chooseGame"].includes(action) && exact(fields, []);
}

export function validApplicationSettingsState(message) {
  const keys = ["version","type","revision","language","uiTheme","interfaceScale","gamePrograms",
    "autostart","busy","error","dataDirectory"];
  for (const key of ["pendingDataDirectory","dataDirectoryError"]) {
    if (Object.hasOwn(message,key)) keys.push(key);
  }
  return exact(message,keys) && message.version === 1 && message.type === "app-settings-state" &&
    integer(message.revision) && typeof message.busy === "boolean" && errorCode(message.error) &&
    ["language","uiTheme","interfaceScale","autostart"].every(action =>
      validApplicationSettingsCommand(action,{value:message[action]})) &&
    Array.isArray(message.gamePrograms) && message.gamePrograms.length <= 16 &&
    message.gamePrograms.every(program => text(program,2048) && program.length > 0) &&
    text(message.dataDirectory,32767) && text(message.pendingDataDirectory ?? "",32767) &&
    errorCode(message.dataDirectoryError ?? "");
}
