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

#include "framepositionqc.h"

#include <algorithm>
#include <cmath>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sys/stat.h>

static const int kMinProfileRows = 8;
static const double kMinTemplateEnergy = 1e-8;

static bool ProfileIsReadable(const std::vector<double> &profile)
{
	if((int)profile.size() < kMinProfileRows) return false;
	for(size_t i = 0; i < profile.size(); ++i)
	{
		if(!std::isfinite(profile[i])) return false;
	}
	return true;
}

int TemplateHalfHeight(int imageHeight)
{
	if(imageHeight <= 1) return 0;
	int half = std::max(12, std::min(imageHeight / 20, 48));
	if(half * 2 + 1 > imageHeight)
		half = (imageHeight - 1) / 2;
	if(half < 0) half = 0;
	return half;
}

int ReferenceRowFromNormalizedTop(int imageHeight, double normalizedFromTop)
{
	if(imageHeight <= 1) return 0;
	if(!std::isfinite(normalizedFromTop)) normalizedFromTop = 0.0;
	if(normalizedFromTop < 0.0) normalizedFromTop = 0.0;
	if(normalizedFromTop > 1.0) normalizedFromTop = 1.0;
	const int row = (int)std::lround(normalizedFromTop * (double)(imageHeight - 1));
	if(row < 0) return 0;
	if(row >= imageHeight) return imageHeight - 1;
	return row;
}

static bool ExtractTemplate(
		const std::vector<double> &profile,
		int referenceRowFromTop,
		std::vector<double> &templ,
		int &windowBegin)
{
	templ.clear();
	windowBegin = 0;
	const int height = (int)profile.size();
	if(height <= 0) return false;

	const int half = TemplateHalfHeight(height);
	int row = referenceRowFromTop;
	if(row < 0) row = 0;
	if(row >= height) row = height - 1;

	int begin = row - half;
	int end = row + half;
	if(begin < 0) begin = 0;
	if(end >= height) end = height - 1;
	if(end < begin) return false;

	templ.assign(profile.begin() + begin, profile.begin() + end + 1);
	windowBegin = begin;
	return (int)templ.size() >= 5;
}

static double TemplateEnergy(const std::vector<double> &templ)
{
	if(templ.empty()) return 0.0;
	double mean = 0.0;
	for(size_t i = 0; i < templ.size(); ++i) mean += templ[i];
	mean /= (double)templ.size();
	double energy = 0.0;
	for(size_t i = 0; i < templ.size(); ++i)
	{
		const double d = templ[i] - mean;
		energy += d * d;
	}
	return energy;
}

bool ReferenceWindowHasSignal(
		const std::vector<double> &profile,
		int referenceRowFromTop)
{
	if(!ProfileIsReadable(profile)) return false;
	std::vector<double> templ;
	int begin = 0;
	if(!ExtractTemplate(profile, referenceRowFromTop, templ, begin))
		return false;
	return TemplateEnergy(templ) >= kMinTemplateEnergy;
}

// Returns 0 when either window is flat.
// A positive best shift means the feature moved down (higher row index).
static double NormalizedCrossCorrelation(
		const std::vector<double> &templ,
		const std::vector<double> &candidate,
		int candBegin)
{
	const int n = (int)templ.size();
	if(n <= 0) return 0.0;
	if(candBegin < 0 || candBegin + n > (int)candidate.size()) return 0.0;

	double meanT = 0.0;
	double meanC = 0.0;
	for(int i = 0; i < n; ++i)
	{
		meanT += templ[i];
		meanC += candidate[candBegin + i];
	}
	meanT /= (double)n;
	meanC /= (double)n;

	double num = 0.0;
	double denT = 0.0;
	double denC = 0.0;
	for(int i = 0; i < n; ++i)
	{
		const double dt = templ[i] - meanT;
		const double dc = candidate[candBegin + i] - meanC;
		num += dt * dc;
		denT += dt * dt;
		denC += dc * dc;
	}
	if(denT < kMinTemplateEnergy || denC < kMinTemplateEnergy) return 0.0;
	double corr = num / std::sqrt(denT * denC);
	if(!std::isfinite(corr)) return 0.0;
	if(corr > 1.0) corr = 1.0;
	if(corr < -1.0) corr = -1.0;
	return corr;
}

FramePositionMatch MatchRowProfiles(
		const std::vector<double> &reference,
		const std::vector<double> &candidate,
		int referenceRowFromTop,
		int tolerancePixels,
		int searchRadiusPixels)
{
	FramePositionMatch result;
	result.readable = false;
	result.matched = false;
	result.outsideTolerance = false;
	result.correlation = 0.0;
	result.deviationPixels = 0;

	if(tolerancePixels < 0) tolerancePixels = 0;
	searchRadiusPixels = ClampSearchRadius(searchRadiusPixels, tolerancePixels);

	if(!ProfileIsReadable(reference) || !ProfileIsReadable(candidate))
		return result;

	std::vector<double> templ;
	int windowBegin = 0;
	if(!ExtractTemplate(reference, referenceRowFromTop, templ, windowBegin))
		return result;

	result.readable = true;
	if(TemplateEnergy(templ) < kMinTemplateEnergy)
	{
		result.matched = false;
		result.correlation = 0.0;
		result.deviationPixels = 0;
		result.outsideTolerance = false;
		return result;
	}

	bool anyWindow = false;
	double bestCorr = -2.0;
	int bestShift = 0;
	for(int shift = -searchRadiusPixels; shift <= searchRadiusPixels; ++shift)
	{
		const int candBegin = windowBegin + shift;
		if(candBegin < 0 || candBegin + (int)templ.size() > (int)candidate.size())
			continue;
		const double corr = NormalizedCrossCorrelation(templ, candidate, candBegin);
		const bool better = (!anyWindow) ||
				(corr > bestCorr + 1e-12) ||
				(std::fabs(corr - bestCorr) <= 1e-12 &&
						std::abs(shift) < std::abs(bestShift));
		if(better)
		{
			anyWindow = true;
			bestCorr = corr;
			bestShift = shift;
		}
	}

	if(!anyWindow)
	{
		result.correlation = 0.0;
		result.deviationPixels = 0;
		result.matched = false;
		result.outsideTolerance = true;
		return result;
	}

	result.correlation = bestCorr;
	result.deviationPixels = bestShift;
	result.matched = bestCorr >= kFramePositionMinCorrelation;
	result.outsideTolerance =
			(bestCorr < kFramePositionMinCorrelation) ||
			(std::abs(bestShift) > tolerancePixels);
	return result;
}

static std::string ParentDirectory(const std::string &path)
{
	const std::string::size_type slash = path.find_last_of('/');
	if(slash == std::string::npos) return std::string();
	if(slash == 0) return "/";
	return path.substr(0, slash);
}

static std::string BaseNameOf(const std::string &path)
{
	const std::string::size_type slash = path.find_last_of('/');
	if(slash == std::string::npos) return path;
	return path.substr(slash + 1);
}

static std::string TrimTrailingSlashes(std::string path)
{
	while(path.size() > 1 && path[path.size() - 1] == '/')
		path.erase(path.size() - 1);
	return path;
}

static bool MakeDirectories(const std::string &path)
{
	if(path.empty()) return false;
	std::string cur;
	for(size_t i = 0; i < path.size(); ++i)
	{
		cur.push_back(path[i]);
		if(path[i] == '/' && cur.size() > 1)
			mkdir(cur.c_str(), 0755);
	}
	if(mkdir(path.c_str(), 0755) != 0 && errno != EEXIST)
		return false;
	struct stat st;
	return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

PortableMoveResult MoveFrameFilePortable(
		const std::string &sourcePath,
		const std::string &destDirIn)
{
	PortableMoveResult result;
	result.moved = false;
	result.skippedSameFile = false;
	result.failed = false;

	struct stat srcStat;
	if(sourcePath.empty() ||
			stat(sourcePath.c_str(), &srcStat) != 0 ||
			!S_ISREG(srcStat.st_mode))
	{
		result.failed = true;
		result.message = "Bronbestand ontbreekt.";
		return result;
	}

	const std::string srcDir = TrimTrailingSlashes(ParentDirectory(sourcePath));
	const std::string destDir = TrimTrailingSlashes(destDirIn);
	if(destDir.empty() || srcDir == destDir)
	{
		result.failed = true;
		result.message = "Bestemmingsmap is de bronmap.";
		return result;
	}
	if(!MakeDirectories(destDir))
	{
		result.failed = true;
		result.message = "Kan bestemmingsmap niet aanmaken.";
		return result;
	}

	const std::string destPath = UniqueDestinationPath(
			destDir, BaseNameOf(sourcePath),
			[](const std::string &path) -> bool
			{
				struct stat st;
				return stat(path.c_str(), &st) == 0;
			});
	if(destPath.empty())
	{
		result.failed = true;
		result.message = "Geen vrije bestandsnaam.";
		return result;
	}
	if(destPath == sourcePath)
	{
		result.skippedSameFile = true;
		result.destinationPath = destPath;
		return result;
	}

	if(std::rename(sourcePath.c_str(), destPath.c_str()) == 0)
	{
		result.moved = true;
		result.destinationPath = destPath;
		return result;
	}

	std::ifstream in(sourcePath.c_str(), std::ios::binary);
	std::ofstream out(destPath.c_str(), std::ios::binary);
	if(!in || !out)
	{
		result.failed = true;
		result.message = "Kopieren mislukt.";
		return result;
	}
	out << in.rdbuf();
	out.flush();
	if(!in || !out)
	{
		out.close();
		std::remove(destPath.c_str());
		result.failed = true;
		result.message = "Kopieren mislukt.";
		return result;
	}
	in.close();
	out.close();
	if(std::remove(sourcePath.c_str()) != 0)
	{
		std::remove(destPath.c_str());
		result.failed = true;
		result.message = "Bron verwijderen na kopie mislukt.";
		return result;
	}
	result.moved = true;
	result.destinationPath = destPath;
	return result;
}

#if defined(QT_CORE_LIB)

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>

static const int kAnalysisWidth = 96;
static const int kMaxAnalysisHeight = 8192;

static QSize AnalysisSizeFor(const QSize &original)
{
	if(!original.isValid() || original.width() <= 0 || original.height() <= 0)
		return QSize();
	int targetW = std::min(kAnalysisWidth, original.width());
	int targetH = original.height();
	if(targetH > kMaxAnalysisHeight)
	{
		const double scale = (double)kMaxAnalysisHeight / (double)targetH;
		targetH = kMaxAnalysisHeight;
		targetW = std::max(1, (int)std::lround((double)targetW * scale));
	}
	return QSize(targetW, targetH);
}

static LoadedRowProfile ProfileFromImage(const QImage &imageIn)
{
	LoadedRowProfile profile;
	profile.readable = false;
	profile.width = 0;
	profile.height = 0;

	if(imageIn.isNull() || imageIn.width() <= 0 || imageIn.height() <= 0)
	{
		profile.error = QString("Beeld is leeg.");
		return profile;
	}

	QImage image = imageIn;
	const QSize target = AnalysisSizeFor(image.size());
	if(target.isValid() &&
			(image.width() != target.width() || image.height() != target.height()))
	{
		image = image.scaled(
				target, Qt::IgnoreAspectRatio, Qt::FastTransformation);
	}

	QImage gray = image.convertToFormat(QImage::Format_Grayscale8);
	if(gray.isNull() || gray.width() <= 0 || gray.height() <= 0)
	{
		profile.error = QString("Grijswaardenconversie mislukt.");
		return profile;
	}

	profile.width = gray.width();
	profile.height = gray.height();
	profile.rows.assign(gray.height(), 0.0);
	for(int y = 0; y < gray.height(); ++y)
	{
		const uchar *line = gray.constScanLine(y);
		if(!line)
		{
			profile.rows.clear();
			profile.readable = false;
			profile.error = QString("Scanregel ontbreekt.");
			return profile;
		}
		double sum = 0.0;
		for(int x = 0; x < gray.width(); ++x)
			sum += (double)line[x];
		profile.rows[y] = sum / ((double)gray.width() * 255.0);
	}
	profile.readable = ProfileIsReadable(profile.rows);
	if(!profile.readable)
		profile.error = QString("Te weinig bruikbare beeldlijnen.");
	return profile;
}

LoadedRowProfile LoadFrameLuminanceProfile(const QString &path)
{
	LoadedRowProfile profile;
	profile.readable = false;
	profile.width = 0;
	profile.height = 0;

	if(path.isEmpty())
	{
		profile.error = QString("Leeg pad.");
		return profile;
	}

	try
	{
		QImageReader reader(path);
		reader.setAutoTransform(true);
		reader.setDecideFormatFromContent(true);
		const QSize scaled = AnalysisSizeFor(reader.size());
		if(scaled.isValid())
			reader.setScaledSize(scaled);

		QImage image = reader.read();
		if(image.isNull())
		{
			QImageReader retry(path);
			retry.setAutoTransform(true);
			retry.setDecideFormatFromContent(true);
			image = retry.read();
		}
		if(image.isNull())
		{
			profile.error = reader.errorString();
			if(profile.error.isEmpty())
				profile.error = QString("Beeld niet leesbaar.");
			return profile;
		}
		return ProfileFromImage(image);
	}
	catch(...)
	{
		profile.readable = false;
		profile.rows.clear();
		profile.error = QString("Beeld niet leesbaar.");
		return profile;
	}
}

static bool SameDirectory(const QString &dirA, const QString &dirB)
{
	const QString cleanA = QDir::cleanPath(QFileInfo(dirA).absoluteFilePath());
	const QString cleanB = QDir::cleanPath(QFileInfo(dirB).absoluteFilePath());
	if(cleanA == cleanB) return true;
	const QString canonA = QFileInfo(cleanA).canonicalFilePath();
	const QString canonB = QFileInfo(cleanB).canonicalFilePath();
	return !canonA.isEmpty() && canonA == canonB;
}

FrameMoveResult MoveFrameToDirectory(
		const QString &sourcePath,
		const QString &destDirIn)
{
	FrameMoveResult result;
	result.moved = false;
	result.skippedSameFile = false;
	result.failed = false;

	const QFileInfo srcInfo(sourcePath);
	if(!srcInfo.exists() || !srcInfo.isFile())
	{
		result.failed = true;
		result.message = QString("Bronbestand ontbreekt.");
		return result;
	}

	const QString destDir = QDir::cleanPath(QFileInfo(destDirIn).absoluteFilePath());
	if(destDir.isEmpty() || SameDirectory(srcInfo.absolutePath(), destDir))
	{
		result.failed = true;
		result.message = QString("Bestemmingsmap is de bronmap.");
		return result;
	}
	if(!QDir().mkpath(destDir))
	{
		result.failed = true;
		result.message = QString("Kan bestemmingsmap niet aanmaken.");
		return result;
	}

	const std::string destPathStd = UniqueDestinationPath(
			destDir.toStdString(),
			srcInfo.fileName().toStdString(),
			[](const std::string &path) -> bool
			{
				return QFileInfo(QString::fromStdString(path)).exists();
			});
	if(destPathStd.empty())
	{
		result.failed = true;
		result.message = QString("Geen vrije bestandsnaam.");
		return result;
	}

	const QString destPath = QString::fromStdString(destPathStd);
	if(QFileInfo(destPath).absoluteFilePath() == srcInfo.absoluteFilePath())
	{
		result.skippedSameFile = true;
		result.destinationPath = destPath;
		return result;
	}

	if(QFile::rename(sourcePath, destPath))
	{
		result.moved = true;
		result.destinationPath = destPath;
		return result;
	}

	if(QFile::copy(sourcePath, destPath))
	{
		if(QFile::remove(sourcePath))
		{
			result.moved = true;
			result.destinationPath = destPath;
			return result;
		}
		QFile::remove(destPath);
	}

	result.failed = true;
	result.message = QString("Verplaatsen mislukt.");
	return result;
}

#endif
