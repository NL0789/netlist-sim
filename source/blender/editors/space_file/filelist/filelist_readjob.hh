/* SPDX-FileCopyrightText: 2007 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spfile
 *
 * Functions used by multiple read-job types.
 */

#pragma once

#include "BLI_listbase.hh"
#include "BLI_mutex.hh"
#include "BKE_report.hh"

namespace blender {

struct BLODataBlockInfo;
struct FileList;
struct FileListInternEntry;
struct Main;
struct wmWindowManager;

struct FileListReadJob {
  Mutex lock;
  char main_filepath[1024 /*FILE_MAX*/] = "";
  Main *current_main = nullptr;
  wmWindowManager *wm = nullptr;
  FileList *filelist = nullptr;

  ReportList reports;

  /**
   * The path currently being read, relative to the filelist root directory.
   * Needed for recursive reading. The full file path is then composed like:
   * `<filelist root>/<cur_relbase>/<file name>`.
   * (whereby the file name may also be a library path within a .blend, e.g.
   * `Materials/Material.001`).
   */
  char cur_relbase[1024 + 258 /*FILE_MAX_LIBEXTRA*/] = "";

  /** Set to request a partial read that only adds files representing #Main data (IDs). */
  bool only_main_data = false;

  /** Shallow copy of #filelist for thread-safe access. */
  FileList *tmp_filelist = nullptr;
};

char *current_relpath_append(const FileListReadJob *job_params, const char *filename);

bool filelist_checkdir_return_always_valid(const FileList * /*filelist*/,
                                           char /*dirpath*/[1024 + 258 /*FILE_MAX_LIBEXTRA*/],
                                           const bool /*do_change*/);

bool filelist_readjob_append_entries(FileListReadJob *job_params,
                                     ListBaseT<FileListInternEntry> *from_entries,
                                     int from_entries_num);

void filelist_readjob_list_lib_add_datablock(
    FileListReadJob *job_params,
    ListBaseT<FileListInternEntry> *entries,
    BLODataBlockInfo *datablock_info,
    const bool prefix_relpath_with_group_name,
    const int idcode,
    const char *group_name);

void filelist_readjob_recursive_dir_add_items(const bool do_lib,
                                              FileListReadJob *job_params,
                                              const bool *stop,
                                              bool *do_update,
                                              float *progress);
void filelist_readjob_directories_and_libraries(const bool do_lib,
                                                FileListReadJob *job_params,
                                                const bool *stop,
                                                bool *do_update,
                                                float *progress);

void filelist_readjob_dir(FileListReadJob *job_params,
                          bool *stop,
                          bool *do_update,
                          float *progress);

}  // namespace blender
