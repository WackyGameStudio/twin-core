from google.protobuf import descriptor as _descriptor
from google.protobuf import message as _message
from collections.abc import Mapping as _Mapping
from typing import ClassVar as _ClassVar, Optional as _Optional, Union as _Union

DESCRIPTOR: _descriptor.FileDescriptor

class RelayMessage(_message.Message):
    __slots__ = ("topic", "payload", "qos", "retain", "seq")
    TOPIC_FIELD_NUMBER: _ClassVar[int]
    PAYLOAD_FIELD_NUMBER: _ClassVar[int]
    QOS_FIELD_NUMBER: _ClassVar[int]
    RETAIN_FIELD_NUMBER: _ClassVar[int]
    SEQ_FIELD_NUMBER: _ClassVar[int]
    topic: str
    payload: bytes
    qos: int
    retain: bool
    seq: int
    def __init__(self, topic: _Optional[str] = ..., payload: _Optional[bytes] = ..., qos: _Optional[int] = ..., retain: _Optional[bool] = ..., seq: _Optional[int] = ...) -> None: ...

class RelaySubscribe(_message.Message):
    __slots__ = ("topic_filter", "qos")
    TOPIC_FILTER_FIELD_NUMBER: _ClassVar[int]
    QOS_FIELD_NUMBER: _ClassVar[int]
    topic_filter: str
    qos: int
    def __init__(self, topic_filter: _Optional[str] = ..., qos: _Optional[int] = ...) -> None: ...

class RelayEnvelope(_message.Message):
    __slots__ = ("publish", "subscribe")
    PUBLISH_FIELD_NUMBER: _ClassVar[int]
    SUBSCRIBE_FIELD_NUMBER: _ClassVar[int]
    publish: RelayMessage
    subscribe: RelaySubscribe
    def __init__(self, publish: _Optional[_Union[RelayMessage, _Mapping]] = ..., subscribe: _Optional[_Union[RelaySubscribe, _Mapping]] = ...) -> None: ...

class RelayOpenRequest(_message.Message):
    __slots__ = ("gateway_name",)
    GATEWAY_NAME_FIELD_NUMBER: _ClassVar[int]
    gateway_name: str
    def __init__(self, gateway_name: _Optional[str] = ...) -> None: ...

class RelayPushResponse(_message.Message):
    __slots__ = ("accepted",)
    ACCEPTED_FIELD_NUMBER: _ClassVar[int]
    accepted: int
    def __init__(self, accepted: _Optional[int] = ...) -> None: ...
