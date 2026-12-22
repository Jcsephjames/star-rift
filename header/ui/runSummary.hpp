#pragma once
#ifndef RUN_SUMMARY_HPP
#define RUN_SUMMARY_HPP

void InitRunSummarySnapshot();
struct RiftRecords { bool score, time; };
RiftRecords NewRiftRecords();
void CaptureRunSummaryRecords();
void UpdateRunSummary();
void DrawRunSummary();
enum class EquipmentLayout { Victory, Debrief };
namespace riftGear { struct PerformanceRows; }
void DrawEquipmentBreakdown(const riftGear::PerformanceRows& rows, int x, int top, int width, EquipmentLayout layout);

#endif
