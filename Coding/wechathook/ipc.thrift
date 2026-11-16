namespace cpp wechatmsgdump.hook

struct StartRequest {
  1: required i64 aesRva;
  2: required binary prologue;
  3: required string journalName;
  4: required string eventName;
}

struct StartReply {
  1: required bool ok;
  2: required string error;
}

struct StopReply {
  1: required bool ok;
}

service HookControl {
  StartReply start(1: StartRequest request);
  StopReply stop();
}
