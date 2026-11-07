#pragma once

#include <cstdint>
#include <string>

#include "core_types.h"

enum class EventType : std::uint16_t
{
	UnknownEvent = 0,
	StageEvent,
	AccountEvent,
	ErrorEvent
};

enum class StageSubType : std::uint16_t
{
	UnknownSubType = 0,
	BeginSubType,
	ProgressSubType,
	EndSubType
};

struct IJCoreEvent
{
	virtual ~IJCoreEvent() = default;
	virtual EventType Type() const = 0;
};

struct JStageEvent final : IJCoreEvent
{
	DecryptStage stage = DecryptStage::UnknownStage;
	StageSubType subType = StageSubType::UnknownSubType;
	std::uint32_t done = 0;
	std::uint32_t total = 0;
	std::string message;

	EventType Type() const override
	{
		return EventType::StageEvent;
	}
};

struct JAccountEvent final : IJCoreEvent
{
	AccountInfo account;

	EventType Type() const override
	{
		return EventType::AccountEvent;
	}
};

struct JErrorEvent final : IJCoreEvent
{
	CoreError code = CoreError::UnknownError;
	DecryptStage stage = DecryptStage::UnknownStage;
	std::string message;

	EventType Type() const override
	{
		return EventType::ErrorEvent;
	}
};
