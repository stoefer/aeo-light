//-----------------------------------------------------------------------------
// This file is part of AEO-Light
//
// Copyright (c) 2016-2025 University of South Carolina
//
// This program is free software; you can redistribute it and/or modify it
// under the terms of the GNU General Public License as published by the
// Free Software Foundation; either version 2 of the License, or (at your
// option) any later version.
//
// AEO-Light is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
// or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License
// for more details.
//
// You should have received a copy of the GNU General Public License along
// with this program; if not, write to the Free Software Foundation, Inc.,
// 59 Temple Place, Suite 330, Boston, MA 02111-1307 USA
//
// Funding for AEO-Light development was provided through a grant from the
// National Endowment for the Humanities
//-----------------------------------------------------------------------------

// Frame position QC
//
// Compare a candidate frame with a reference frame by normalized
// cross-correlation of luminance row profiles (one mean per image row,
// values in 0..1).
//
// The reference template is a vertical window of the reference profile
// centered on the reference line. The best shift of that window inside
// [-searchRadius, +searchRadius] is the deviation in pixels.
//
// Sign: a positive deviation means the matched feature sits lower in the
// candidate than in the reference (image rows increase downward, so the
// feature moved down). A negative deviation means it moved up.
//
// A readable frame is outside tolerance when the best correlation is below
// kFramePositionMinCorrelation (~0.35) or abs(deviation) exceeds the
// tolerance. Unreadable profiles are not a reason to move the file.
// A flat reference window has no feature to lock onto, so it is not a
// successful match and does not mark frames outside tolerance.

#ifndef FRAMEPOSITIONQC_H
#define FRAMEPOSITIONQC_H

#include <string>
#include <vector>

static const double kFramePositionMinCorrelation = 0.35;
static const int kDefaultPositionTolerancePx = 8;

struct FramePositionMatch
{
	bool readable;
	bool matched;
	bool outsideTolerance;
	double correlation;
	int deviationPixels;
};

int TemplateHalfHeight(int imageHeight);
int ReferenceRowFromNormalizedTop(int imageHeight, double normalizedFromTop);
bool ReferenceWindowHasSignal(
		const std::vector<double> &profile,
		int referenceRowFromTop);
FramePositionMatch MatchRowProfiles(
		const std::vector<double> &reference,
		const std::vector<double> &candidate,
		int referenceRowFromTop,
		int tolerancePixels,
		int searchRadiusPixels);

inline bool ShouldMoveFrame(const FramePositionMatch &match)
{
	return match.readable && match.outsideTolerance;
}

inline int DefaultSearchRadius(int tolerancePixels)
{
	if(tolerancePixels < 0) tolerancePixels = 0;
	const int scaled = tolerancePixels * 3;
	return (scaled > 120) ? scaled : 120;
}

inline int ClampSearchRadius(int searchRadiusPixels, int tolerancePixels)
{
	if(tolerancePixels < 0) tolerancePixels = 0;
	if(searchRadiusPixels < tolerancePixels) return tolerancePixels;
	return searchRadiusPixels;
}

template <typename ExistsFn>
inline std::string UniqueDestinationPath(
		const std::string &destDir,
		const std::string &fileName,
		ExistsFn exists)
{
	std::string dir = destDir;
	while(dir.size() > 1 && (dir[dir.size() - 1] == '/' || dir[dir.size() - 1] == '\\'))
		dir.erase(dir.size() - 1);

	auto join = [&dir](const std::string &name) -> std::string
	{
		if(dir.empty()) return name;
		return dir + "/" + name;
	};

	const std::string first = join(fileName);
	if(!exists(first)) return first;

	std::string stem = fileName;
	std::string ext;
	const std::string::size_type dot = fileName.find_last_of('.');
	if(dot != std::string::npos && dot != 0)
	{
		stem = fileName.substr(0, dot);
		ext = fileName.substr(dot);
	}

	for(int n = 1; n < 100000; ++n)
	{
		const std::string candidate =
				join(stem + "_" + std::to_string(n) + ext);
		if(!exists(candidate)) return candidate;
	}
	return std::string();
}

struct PortableMoveResult
{
	bool moved;
	bool skippedSameFile;
	bool failed;
	std::string destinationPath;
	std::string message;
};

PortableMoveResult MoveFrameFilePortable(
		const std::string &sourcePath,
		const std::string &destDir);

#if defined(QT_CORE_LIB)
#include <QString>

struct LoadedRowProfile
{
	bool readable;
	int width;
	int height;
	std::vector<double> rows;
	QString error;
};

LoadedRowProfile LoadFrameLuminanceProfile(const QString &path);

struct FrameMoveResult
{
	bool moved;
	bool skippedSameFile;
	bool failed;
	QString destinationPath;
	QString message;
};

FrameMoveResult MoveFrameToDirectory(
		const QString &sourcePath,
		const QString &destDir);
#endif

#endif
