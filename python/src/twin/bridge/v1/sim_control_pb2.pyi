from google.protobuf import descriptor as _descriptor
from google.protobuf import message as _message
from typing import ClassVar as _ClassVar, Optional as _Optional

DESCRIPTOR: _descriptor.FileDescriptor

class GetInfoRequest(_message.Message):
    __slots__ = ()
    def __init__(self) -> None: ...

class GetInfoResponse(_message.Message):
    __slots__ = ("protocol_version", "engine_version", "project_name", "twin_core_version")
    PROTOCOL_VERSION_FIELD_NUMBER: _ClassVar[int]
    ENGINE_VERSION_FIELD_NUMBER: _ClassVar[int]
    PROJECT_NAME_FIELD_NUMBER: _ClassVar[int]
    TWIN_CORE_VERSION_FIELD_NUMBER: _ClassVar[int]
    protocol_version: int
    engine_version: str
    project_name: str
    twin_core_version: str
    def __init__(self, protocol_version: _Optional[int] = ..., engine_version: _Optional[str] = ..., project_name: _Optional[str] = ..., twin_core_version: _Optional[str] = ...) -> None: ...
