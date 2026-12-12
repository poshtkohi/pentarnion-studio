if(NOT DEFINED RUNNER OR NOT DEFINED TEST_ROOT)
  message(FATAL_ERROR "Set RUNNER and TEST_ROOT for the movie smoke test")
endif()
file(MAKE_DIRECTORY "${TEST_ROOT}")
string(RANDOM LENGTH 16 ALPHABET "0123456789abcdef" run_id)
set(out "${TEST_ROOT}/interactive-movie-${run_id}")
file(MAKE_DIRECTORY "${out}")
file(WRITE "${out}/record.p" [=[
figure(1);
record clip=moviecreate(1,options(fps=12,max_frames=24));
matrix grid=linspace(-1,1,9);
[matrix X,matrix Y]=meshgrid(grid,grid);
for (step=1:24) {
    subplot(2,2,1);
    realmatrix Z=cos(X.*X+Y.*Y-0.25*step);
    surf(grid,grid,Z);
    figcamera(1,1,options(azimuth=-54+3*step,elevation=25));
    title("Surface");
    subplot(2,2,3);
    plot(grid,cos(grid.*grid-0.25*step));
    title("Matching cross section");
    integer frame=moviecapture(clip);
    assert(frame==step);
}
record status=movieinfo(clip);
assert(status.frames==24 && status.duration_seconds==2);
movieseek(clip,13);
assert(movieinfo(clip).position==13 && movieinfo(clip).state=="paused");
close(1);
figure(1);
plot(grid,grid);
record avi=movieexport(clip,"capture.avi",
    options(format="avi",width=641,height=600,fps=12));
movieexport(clip,"matching-frames",options(format="png",width=641,height=600,fps=12));
record png=movieexport(clip,"frames",
    options(format="png",width=641,height=600,fps=24));
record repeated=movieexport(clip,"frames",
    options(format="png",width=481,height=560,fps=24,overwrite=true));
assert(avi.frames==24 && avi.duration_seconds==2 && avi.width==641);
assert(png.frames==24 && png.duration_seconds==1 && png.height==600);
assert(repeated.width==481);
movieclose(clip);
assert(movieinfo(clip).state=="closed");
]=])
function(run source expected)
  execute_process(COMMAND "${RUNNER}" --headless-figures "${out}/${source}"
    WORKING_DIRECTORY "${out}" RESULT_VARIABLE exit_code OUTPUT_VARIABLE stdout ERROR_VARIABLE stderr)
  if(expected STREQUAL "success")
    if(NOT exit_code EQUAL 0)
      message(FATAL_ERROR "${source} should succeed, exit ${exit_code}\n${stdout}\n${stderr}")
    endif()
  elseif(exit_code EQUAL 0 OR NOT stderr MATCHES "${expected}")
    message(FATAL_ERROR "${source} should report ${expected}, exit ${exit_code}\n${stdout}\n${stderr}")
  endif()
endfunction()
run("record.p" success)
file(WRITE "${out}/paired-capture.p" [=[
figure(1);
record clip = moviecreate(1, options(max_frames=65));
for (frame = 1:65) {
    subplot(1, 2, 1);
    plot([0, 1], [0, frame]);
    subplot(1, 2, 2);
    plot([0, 1], [frame, 0]);
    moviecapture(clip);
}
assert(movieinfo(clip).frames == 65);
]=])
run("paired-capture.p" success)
file(WRITE "${out}/figures-without-recording.p" [=[
figure(1);
for (frame = 1:256) {
    plot([0, 1], [0, frame]);
}
]=])
run("figures-without-recording.p" "Figure actions exceed the configured request budget")
file(READ "${out}/capture.avi" riff LIMIT 12 HEX)
if(NOT riff MATCHES "^52494646........41564920$")
  message(FATAL_ERROR "AVI RIFF header mismatch ${riff}")
endif()
file(READ "${out}/capture.avi" dimensions OFFSET 64 LIMIT 8 HEX)
if(NOT dimensions STREQUAL "8102000058020000")
  message(FATAL_ERROR "AVI frame dimensions differ: ${dimensions}")
endif()
if(DEFINED DECODER)
  execute_process(COMMAND "${DECODER}" "${out}" RESULT_VARIABLE decoded)
  if(NOT decoded EQUAL 0)
    message(FATAL_ERROR "Independent PNG and AVI decode and comparison failed")
  endif()
endif()
file(GLOB frames "${out}/frames/frame-*.png")
list(LENGTH frames frame_count)
if(NOT frame_count EQUAL 24)
  message(FATAL_ERROR "Expected 24 recorded PNGs, found ${frame_count}")
endif()
file(READ "${out}/frames/frame-0001.png" png_header OFFSET 16 LIMIT 8 HEX)
if(NOT png_header STREQUAL "000001e100000230")
  message(FATAL_ERROR "Re-exported PNG frame dimensions differ: ${png_header}")
endif()
file(STRINGS "${out}/frames/manifest.csv" entries)
list(LENGTH entries entries_count)
list(GET entries 14 middle)
if(NOT entries_count EQUAL 26 OR NOT middle STREQUAL "13,0.5,frame-0013.png,481,560,24,complete")
  message(FATAL_ERROR "PNG manifest does not describe 24 ordered frames at 24 FPS")
endif()
file(SHA256 "${out}/frames/frame-0001.png" initial)
file(SHA256 "${out}/frames/frame-0013.png" central)
file(SHA256 "${out}/frames/frame-0024.png" last)
if(initial STREQUAL central OR initial STREQUAL last OR central STREQUAL last)
  message(FATAL_ERROR "Fast-loop frames must retain distinct snapshots")
endif()
file(WRITE "${out}/forged.p" [=[
figure(1);
plot([0,1],[0,1]);
record fake=options(figure=1);
moviecapture(fake);
]=])
run("forged.p" "Expected a live recording handle")
file(WRITE "${out}/generation.p" [=[
figure(2);
plot([0,1],[0,1]);
record clip=moviecreate(2);
moviecapture(clip);
close(2);
figure(2);
plot([0,1],[1,0]);
moviecapture(clip);
]=])
run("generation.p" "source figure closed and its number was reused")
file(WRITE "${out}/mp4.p" [=[
figure(1);
record clip=moviecreate(1,options(fps=12));
for (step=1:3) {
    plot([0,1],[0,step]);
    moviecapture(clip);
}
if (uicapabilities().mp4) {
    record saved=movieexport(clip,"capture.mp4",
        options(format="mp4",width=640,height=360,fps=12));
    assert(saved.codec=="H.264" && saved.format=="mp4" && saved.frames==3);
    assert(saved.duration_seconds==0.25 && saved.width==640 && saved.height==360);
    display("STUDIO_MP4_EXPORTED");
} else {
    display("STUDIO_MP4_UNAVAILABLE");
}
]=])
execute_process(COMMAND "${RUNNER}" --headless-figures "${out}/mp4.p"
  WORKING_DIRECTORY "${out}" RESULT_VARIABLE mp4_exit OUTPUT_VARIABLE mp4_output ERROR_VARIABLE mp4_errors)
if(NOT mp4_exit EQUAL 0)
  message(FATAL_ERROR "MP4 capability/export test failed (${mp4_exit})\n${mp4_output}\n${mp4_errors}")
endif()
if(mp4_output MATCHES "STUDIO_MP4_EXPORTED")
  file(READ "${out}/capture.mp4" signature OFFSET 4 LIMIT 4 HEX)
  if(NOT signature STREQUAL "66747970")
    message(FATAL_ERROR "MP4 export has an invalid file-type box")
  endif()
elseif(mp4_output MATCHES "STUDIO_MP4_UNAVAILABLE")
  file(WRITE "${out}/unsupported-mp4.p" [=[
figure(1);
plot([0,1],[0,1]);
record clip=moviecreate(1);
moviecapture(clip);
movieexport(clip,"capture.mp4",options(format="mp4"));
]=])
  run("unsupported-mp4.p" "MP4 requires Windows Media Foundation")
  if(EXISTS "${out}/capture.mp4")
    message(FATAL_ERROR "Unsupported MP4 must not create a file")
  endif()
else()
  message(FATAL_ERROR "The MP4 capability test reported neither availability nor an export")
endif()
file(WRITE "${out}/trajectory.p" [=[
assert(uicapabilities().trajectory_movies);
figure(32);
plot3([0,1,4],[0,2,4],[0,0,1]);
matrix timestamps=[2,5,15];
matrix positions=[0,0,0,10,0,0;1,2,0,8,2,0;4,4,1,5,4,1];
matrix reference=[0,0,0,10,0,0;4,4,2,6,4,3];
record film=moviecreate(32,options(times=timestamps,tracks=positions,reference_tracks=reference,
    fps=12,duration_seconds=500,trail_time=1.5));
record slow=movieinfo(film);
assert(slow.frames==6000 && slow.duration_seconds==500 && slow.position==1);
assert(slow.retained_bytes<65536);
movieseek(film,202);
assert(movieinfo(film).position==202);
movieseek(film,3001);
assert(movieinfo(film).display_time==250);
movieseek(film,6000);
assert(abs(movieinfo(film).display_time-(5999/12.0))<1e-10);
movieseek(film,1);
assert(movieinfo(film).display_time==0);
record fast=moviecreate(32,options(times=timestamps,tracks=positions,reference_tracks=reference,
    fps=12,duration_seconds=50,trail_time=1.5));
assert(movieinfo(fast).frames==600 && movieinfo(fast).duration_seconds==50);
function void replay(real seconds,matrix saved,matrix tracks) {
    record clip=moviecreate(32,options(times=saved,tracks=tracks,fps=12,duration_seconds=seconds));
    assert(movieinfo(clip).frames==600 && movieinfo(clip).duration_seconds==50);
}
real selected=50;
callback playDuration=@(real seconds)=>replay(seconds,timestamps,positions);
record panel=uipanel("trajectoryDuration",32,options());
uislider(panel,"seconds",selected,options(min=1,max=500,step=1,update="run"));
uibutton(panel,"apply",options(role="run"));
uion(panel,@playDuration);
uishow(panel);
uirun(panel);
record rounded=moviecreate(32,options(times=timestamps,tracks=positions,
    fps=12,duration_seconds=1.07,trail_time=1.5));
assert(movieinfo(rounded).frames==13 && movieinfo(rounded).duration_seconds==1.07);
record brief=moviecreate(32,options(times=timestamps,tracks=positions,
    fps=12,duration_seconds=0.1,trail_time=0));
assert(movieinfo(brief).frames==2 && movieinfo(brief).duration_seconds==0.1);
record saved=movieexport(brief,"trajectory-frames",options(format="png",width=256,height=192));
assert(saved.frames==2);
]=])
run("trajectory.p" success)
file(SHA256 "${out}/trajectory-frames/frame-0001.png" first_sample)
file(SHA256 "${out}/trajectory-frames/frame-0002.png" last_sample)
if(first_sample STREQUAL last_sample)
  message(FATAL_ERROR "Exported trajectory endpoints must be distinct")
endif()
function(reject_trajectory name settings expected)
  file(WRITE "${out}/${name}.p"
    "figure(1); plot3([0,1],[0,1],[0,1]); record clip=moviecreate(1,options(${settings}));")
  run("${name}.p" "${expected}")
endfunction()
set(valid_tracks "times=[0,1],tracks=[0,0,0;1,1,1],duration_seconds=1")
reject_trajectory("unknown-trajectory-option" "${valid_tracks},duration_second=1" "Unknown analysis option: duration_second")
reject_trajectory("missing-trajectory-duration" "times=[0,1],tracks=[0,0,0;1,1,1]" "requires times, tracks and duration_seconds")
reject_trajectory("trajectory-time-order" "times=[0,0],tracks=[0,0,0;1,1,1],duration_seconds=1" "strictly increasing real samples")
reject_trajectory("trajectory-track-count" "times=[0,1,2],tracks=[0,0,0;1,1,1],duration_seconds=1" "one row for every saved time")
reject_trajectory("trajectory-track-shape" "times=[0,1],tracks=[0,0;1,1],duration_seconds=1" "three coordinate columns per body")
reject_trajectory("trajectory-reference-shape" "${valid_tracks},reference_tracks=[0,0,0,1,1,1;1,1,1,0,0,0]" "same number of bodies")
reject_trajectory("trajectory-fps" "${valid_tracks},fps=61" "Use 1 to 60 fps")
reject_trajectory("trajectory-duration" "times=[0,1],tracks=[0,0,0;1,1,1],duration_seconds=0" "positive playback duration")
reject_trajectory("trajectory-negative-trail" "${valid_tracks},trail_time=-1" "trail_time must be nonnegative")
reject_trajectory("trajectory-capture-limit" "${valid_tracks},max_frames=240" "max_frames is only for captured figure recordings")
reject_trajectory("legacy-capture-limit" "max_frames=241" "max_frames is outside its bounded integer range")
message(STATUS "Movie recording and on-demand trajectory playback verified in ${out}")
