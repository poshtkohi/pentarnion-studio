R"PENTA_M(
function out=penta_plot_csv(name,varargin)
persistent root styleNames styleFiles
out=[];
switch name
case 'root'
    root=fileparts(varargin{1});
    styleNames={};styleFiles={};
    return
case 'style_assets'
    styleNames=varargin{1};styleFiles=varargin{2};
    if numel(styleNames)~=numel(styleFiles),error('Invalid bundle plot template index');end
    return
case 'loadplottemplate'
    index=find(strcmp(styleNames,varargin{1}),1);
    if isempty(index),error('Plot template is not in the checked export bundle');end
    penta_wave_load_template(gca,penta_bundle_plot_path(root,styleFiles{index}));
    return
case 'writematrix'
    settings=struct;
    if numel(varargin)==3,settings=varargin{3};end
    penta_wave_write_csv(varargin{1},penta_bundle_plot_path(root,varargin{2}),settings);
    return
case 'uicapabilities'
    out=penta_wave_movie_capabilities();
    return
case {'moviecreate','movieinfo','moviecapture','movieexport','movieclose'}
    out=penta_wave_movie(name,root,varargin{:});
    return
case 'readmatrix'
    out=penta_numeric_csv(penta_bundle_plot_path(root,varargin{1}));
    return
case 'figure'
    number=varargin{1}; label=varargin{2};
    if isempty(number), fig=figure(); else, fig=figure(number); end
    if ~isempty(label), fig.Name=label; end
    if numel(varargin)>2 && ~isempty(varargin{3})
        fig.NumberTitle=penta_plot_flag(varargin{3});
    end
    return
case 'subplot'
    fig=gcf;
    layout=getappdata(fig,'penta_plot_tiles');
    shape=[varargin{1},varargin{2}];
    if isempty(layout) || ~isvalid(layout) || ~isequal(layout.GridSize,shape)
        layout=tiledlayout(fig,shape(1),shape(2));
        setappdata(fig,'penta_plot_tiles',layout);
    end
    ax=nexttile(layout,varargin{3});
    setappdata(ax,'penta_subplot_number',varargin{3});
    return
case 'figcamera'
    figures=findall(groot,'Type','figure','Number',varargin{1});
    if isempty(figures), error('figcamera requires an existing figure'); end
    axesList=findall(figures(1),'Type','axes');
    ax=[];
    for item=reshape(axesList,1,[])
        panel=getappdata(item,'penta_subplot_number');
        if isempty(panel), panel=1; end
        if panel==varargin{2}
            ax=item;
            break
        end
    end
    if isempty(ax) || ~isequal(getappdata(ax,'penta_plot_dimension'),3)
        error('figcamera requires an existing three-dimensional subplot');
    end
    settings=penta_plot_options(varargin{3},{'azimuth','elevation'},name);
    angles=view(ax);
    view(ax,penta_plot_get(settings,'azimuth',angles(1)-180)+180, ...
        penta_plot_get(settings,'elevation',angles(2)));
    return
case 'exportgraphics'
    options=struct;
    if numel(varargin)>1, options=varargin{2}; end
    penta_portable_export_graphics(gcf,penta_bundle_plot_path(root,varargin{1}),options);
    return
end

ax=gca;
switch name
case 'plot'
    penta_coordinate_plot(ax,varargin{1},varargin{2},varargin{3});
case 'meshplot'
    penta_wave_marker_mesh(ax,varargin{1});
case {'title','xlabel','ylabel','zlabel','caption'}
    value=penta_wave_plot_label(varargin{1},varargin(2:end));
    penta_set_plot_label(ax,name,value);
    penta_apply_plot_style(ax,struct);
case {'hold','grid'}
    mode=varargin{1};
    if ~ismember(mode,{'on','off'}), error('%s requires on or off',name); end
    if strcmp(name,'grid'), field='grid_visible'; else, field='hold'; end
    penta_apply_plot_style(ax,struct(field,strcmp(mode,'on')));
case 'plotstyle'
    settings=penta_plot_options(varargin{1},{'font_family','font_size','line_width', ...
        'line_style','colors','legend_visible','context_visible','title_near_axes','equal','hold','grid_visible',...
        'legend_location','legend_box','color_limits','color_map'},name);
    penta_apply_plot_style(ax,settings);
case 'legend'
    penta_checked_legend(ax,varargin);
case {'axis','xlim','ylim','zlim'}
    penta_plot_bounds(ax,name,varargin{1});
otherwise
    error('Unsupported portable plotting command %s',name);
end
end

function path=penta_bundle_plot_path(root,name)
    if isempty(root)
        root=fileparts(mfilename('fullpath'));
    end
    name=strrep(char(name),'\','/');
    pieces=strsplit(name,'/','CollapseDelimiters',false);
    if any(cellfun(@(piece) isempty(piece) || strcmp(piece,'.') || strcmp(piece,'..') || contains(piece,':'),pieces))
        error('Use a relative path inside the export bundle');
    end
    path=fullfile(root,pieces{:});
    if usejava('jvm')
        root=char(java.io.File(root).getCanonicalPath());
        path=char(java.io.File(path).getCanonicalPath());
        if ispc, inside=startsWith(lower(path),[lower(root),filesep]);
        else, inside=startsWith(path,[root,filesep]); end
        if ~inside, error('File path escapes the export bundle'); end
    end
end

function result=penta_numeric_csv(path)
    [~,~,extension]=fileparts(path);
    if ~strcmpi(extension,'.csv'), error('Portable readmatrix requires a numeric CSV file'); end
    contents=fileread(path);
    if ~isempty(contents) && contents(1)==char(65279), contents=contents(2:end); end
    if isempty(contents), result=zeros(0,0); return; end
    rows=regexp(contents,'\r\n|\r|\n','split');
    if isempty(rows{end}), rows(end)=[]; end
    count=numel(strsplit(rows{1},',','CollapseDelimiters',false));
    result=zeros(numel(rows),count);
    numerical='^[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?$';
    for row=1:numel(rows)
        fields=strsplit(rows{row},',','CollapseDelimiters',false);
        if numel(fields)~=count, error('CSV rows must have a consistent, nonempty shape'); end
        for column=1:count
            field=fields{column};
            if startsWith(field,'"')
                quoted=regexp(field,'^"([^"]*)"[ \t]*$','tokens','once');
                if isempty(quoted), error('Malformed quoted CSV field'); end
                field=quoted{1};
            end
            field=strtrim(field);
            if isempty(regexp(field,numerical,'once'))
                error('Portable CSV files must contain finite real values without a header');
            end
            result(row,column)=str2double(field);
        end
    end
    if any(~isfinite(result(:))), error('Portable CSV files must contain finite real values'); end
end

function options=penta_plot_options(options,allowed,operation)
    fields=fieldnames(options);
    for k=1:numel(fields)
        if ~ismember(fields{k},allowed), error('%s does not support option %s',operation,fields{k}); end
    end
end

function out=penta_plot_get(options,field,default)
    if isfield(options,field), out=options.(field); else, out=default; end
end

function mode=penta_plot_flag(flag)
    if ~isscalar(flag) || (flag~=0 && flag~=1), error('Plot flags must be 0 or 1'); end
    if flag, mode='on'; else, mode='off'; end
end

function out=penta_plot_text(text)
    % Keep the contents of Studio's hexadecimal colour markup in target math text.
    out=regexprep(text,'\\textcolor\{#[0-9a-fA-F]{6}\}','');
end

function penta_set_plot_label(ax,name,value)
if strcmp(name,'xlabel') || strcmp(name,'caption')
    setappdata(ax,['penta_plot_',name],value);
    label=getappdata(ax,'penta_plot_xlabel');
    caption=getappdata(ax,'penta_plot_caption');
    lines={label;caption};
    lines=lines(~cellfun(@isempty,lines));
    [lines,interpreter]=penta_plot_latex_lines(lines);
    xlabel(ax,lines,'Interpreter',interpreter);
    return
end
if strcmp(name,'title')
    rows=penta_plot_array_title(value);
    if ~isempty(rows)
        title(ax,rows,'Interpreter','none');
        return
    end
end
[lines,interpreter]=penta_plot_latex_lines({value});
switch name
case 'title', title(ax,lines{1},'Interpreter',interpreter);
case 'ylabel', ylabel(ax,lines{1},'Interpreter',interpreter);
case 'zlabel', zlabel(ax,lines{1},'Interpreter',interpreter);
end
end

function [lines,interpreter]=penta_plot_latex_lines(lines)
% Wrap each line in one math expression for MATLAB's LaTeX renderer.
% Use upright letters and explicit spaces for the intervening prose.
pieces=cellfun(@(line)regexp(line,'(?<!\\)\$','split'),lines,'UniformOutput',false);
math=cellfun(@(parts)numel(parts)>=3 && mod(numel(parts),2)==1,pieces);
interpreter='none';
if ~any(math),return;end
interpreter='latex';
for row=1:numel(lines)
    parts=pieces{row};
    if ~math(row),parts=lines(row);end
    for k=1:2:numel(parts)
        plain=parts{k};
        if isempty(plain),continue;end
        plain=regexprep(plain,'([#$%&_{}])','\\$1');
        plain=strrep(plain,char(183),'\cdot{}');
        plain=regexprep(plain,'\s+','\\ ');
        parts{k}=['\mathrm{',plain,'}'];
    end
    lines{row}=['$',strjoin(parts,''),'$'];
end
end

function rows=penta_plot_array_title(value)
    tokens=regexp(value,'^\$\\begin\{array\}\{[lcr]+\}(.*?)\\end\{array\}\$$','tokens','once');
    if isempty(tokens),rows={};return;end
    % Preserve the contents of a Studio title array as separate text rows.
    plain=regexprep(tokens{1},'\\text(?:bf|rm)?\{([^{}]*)\}','$1');
    for digit=0:9,plain=strrep(plain,['_',num2str(digit)],char(8320+digit));end
    plain=regexprep(plain,'\\(?:qquad|quad|;|,)',' ');
    plain=regexprep(plain,'\\(sin|cos|exp|log)\s*','$1 ');
    plain=regexprep(plain,'[{}]','');
    rows=strsplit(plain,'\\');
    for row=1:numel(rows)
        cells=strsplit(rows{row},'&');
        cells=cellfun(@(text)strtrim(regexprep(text,'\s+',' ')),cells,'UniformOutput',false);
        rows{row}=strjoin(cells,'     ');
    end
end

function lines=penta_plot_lines(ax)
    lines=flipud(findobj(ax,'Type','line'));
    lines=lines(~arrayfun(@(item)isappdata(item,'penta_marker_proxy'),lines));
end

function penta_coordinate_plot(ax,dimension,axesNumbers,coordinates)
    if axesNumbers(1)>=0
        error('Use the algebra plot adapter for projections');
    end
    lengths=cellfun(@numel,coordinates);
    if numel(lengths)~=dimension || any(lengths~=lengths(1))
        error('Plot coordinates must have matching lengths');
    end
    options=getappdata(ax,'penta_plot_style');
    if isempty(options), options=struct; end
    held=penta_plot_get(options,'hold',false);
    previous=getappdata(ax,'penta_plot_dimension');
    if ~isempty(previous) && previous~=dimension && held && ~isempty(penta_plot_lines(ax))
        error('Held plots must have the same dimensions');
    end
    if ~held, penta_wave_clear_plot(ax,false); end
    order=ax.ColorOrder;
    color=order(1+mod(numel(penta_plot_lines(ax)),size(order,1)),:);
    if dimension==3
        line(ax,coordinates{1}(:),coordinates{2}(:),coordinates{3}(:),'Color',color);
        if ~isequal(previous,3), view(ax,3); end
    else
        line(ax,coordinates{1}(:),coordinates{2}(:),'Color',color);
        if ~isequal(previous,2), view(ax,2); end
    end
    setappdata(ax,'penta_plot_dimension',dimension);
    penta_apply_plot_style(ax,options);
end

function penta_apply_plot_style(ax,updates)
    options=getappdata(ax,'penta_plot_style');
    if isempty(options), options=struct; end
    keys=fieldnames(updates);
    for k=1:numel(keys), options.(keys{k})=updates.(keys{k}); end
    setappdata(ax,'penta_plot_style',options);
    if isfield(options,'font_family')
        switch options.font_family
        case 'serif', ax.FontName='Times New Roman';
        case 'sans', ax.FontName='Helvetica';
        case 'mono', ax.FontName='Courier New';
        otherwise, error('Invalid plot font family');
        end
    end
    if isfield(options,'font_size'), ax.FontSize=options.font_size; end
    ax.TitleFontSizeMultiplier=1;
    ax.LabelFontSizeMultiplier=1;
    ax.TitleFontWeight='normal';
    grid(ax,penta_plot_flag(penta_plot_get(options,'grid_visible',true)));
    box(ax,'on');
    if isfield(options,'equal')
        if options.equal, daspect(ax,[1,1,1]); else, daspect(ax,'auto'); end
    end
    if isfield(options,'title_near_axes') && options.title_near_axes
        % MATLAB positions the title in its native axes margin.
        ax.Title.VerticalAlignment='bottom';
    end
    if isfield(options,'legend_visible') && ~isempty(ax.Legend) && isgraphics(ax.Legend)
        ax.Legend.Visible=penta_plot_flag(options.legend_visible);
    end
    lines=penta_plot_lines(ax);
    penta_wave_apply_field_style(ax,options);
    if isfield(options,'colors')
        colors=options.colors;
        if size(colors,2)~=3 || isempty(colors) || any(~isfinite(colors(:)) | colors(:)<0 | colors(:)>1)
            error('Plot palette requires RGB rows with entries from 0 to 1');
        end
        artists=penta_wave_artists(ax);
        for k=1:numel(artists)
            color=colors(1+mod(k-1,size(colors,1)),:);
            if isequal(getappdata(artists(k),'penta_mesh_marker'),true)
                artists(k).FaceColor=color;
                proxy=getappdata(artists(k),'penta_marker_proxy');
                if ~isempty(proxy)&&isgraphics(proxy)
                    set(proxy,'Color',color,'MarkerFaceColor',color);
                end
            else
                artists(k).Color=color;
            end
        end
    end
    if isfield(options,'line_width'), set(lines,'LineWidth',options.line_width); end
    if isfield(options,'line_style')
        switches=struct('solid','-','dash','--','dot',':','dashdot','-.');
        set(lines,'LineStyle',switches.(options.line_style));
    end
end

function penta_checked_legend(ax,labels)
    options=struct;
    if isstruct(labels{end}), options=labels{end}; labels(end)=[]; end
    options=penta_plot_options(options,{'location','position','columns','font_size','box'},'legend');
    if numel(labels)==1 && ismember(labels{1},{'on','off'})
        penta_apply_plot_style(ax,struct('legend_visible',strcmp(labels{1},'on')));
        return
    end
    for k=1:numel(labels), labels{k}=penta_plot_text(labels{k}); end
    [labels,interpreter]=penta_plot_latex_lines(labels);
    style=getappdata(ax,'penta_plot_style');if isempty(style),style=struct;end
    location=penta_plot_get(options,'location',penta_plot_get(style,'legend_location','auto'));
    if strcmp(location,'auto'), location='best'; end
    if strcmp(location,'outside'), location='southoutside'; end
    lines=penta_wave_artists(ax);
    count=min(numel(lines),numel(labels));
    if count==0, return; end
    handles=gobjects(count,1);
    for k=1:count
        handles(k)=penta_wave_legend_artist(ax,lines(k));
    end
    key=legend(ax,handles,labels(1:count),'Location',location,'Interpreter',interpreter,'AutoUpdate','off');
    key.NumColumns=max(1,penta_plot_get(options,'columns',1));
    key.Box=penta_plot_flag(penta_plot_get(options,'box',penta_plot_get(style,'legend_box',true)));
    if isfield(options,'font_size'), key.FontSize=options.font_size; end
    position=penta_plot_get(options,'position',[]);
    if ~isempty(position)
        if numel(position)~=2 || any(~isfinite(position(:)) | position(:)<0 | position(:)>1)
            error('Legend position requires an [x, y] pair in normalized axes coordinates');
        end
        setappdata(key,'penta_legend_position',position);
        drawnow;
        penta_position_legend(ax,key);
    end
    penta_apply_plot_style(ax,struct('legend_visible',true));
end

function penta_position_legend(ax,key)
    position=getappdata(key,'penta_legend_position');
    if isempty(position), return; end
    % Legend and axes use the same parent coordinate system. Recompute their
    % normalized geometry after a tile layout or figure size change.
    key.Units='normalized';
    oldUnits=ax.Units;
    ax.Units='normalized';
    bounds=ax.Position;
    ax.Units=oldUnits;
    rect=key.Position;
    centre=bounds(1:2)+position(:)'.*bounds(3:4);
    rect(1:2)=max(bounds(1:2),min(centre-rect(3:4)/2,bounds(1:2)+bounds(3:4)-rect(3:4)));
    key.Location='none';
    key.Position=rect;
end

function penta_plot_bounds(ax,name,arg)
    if ischar(arg) || isstring(arg)
        if strcmp(name,'axis') && strcmp(arg,'equal')
            penta_apply_plot_style(ax,struct('equal',true));
            return
        end
        if ~strcmp(arg,'auto'), error('Axis mode must be auto or equal'); end
        if strcmp(name,'axis'), penta_apply_plot_style(ax,struct('equal',false)); end
    else
        arg=reshape(arg,1,[]);
        wanted=2;
        if strcmp(name,'axis'), wanted=[4,6]; end
        if ~ismember(numel(arg),wanted) || any(~isfinite(arg)) || any(arg(1:2:end)>=arg(2:2:end))
            error('Axis bounds require two finite increasing values per axis');
        end
    end
    switch name
    case 'axis', axis(ax,arg);
    case 'xlim', xlim(ax,arg);
    case 'ylim', ylim(ax,arg);
    case 'zlim', zlim(ax,arg);
    end
end

function penta_portable_export_graphics(fig,path,options)
    options=penta_plot_options(options,{'width_cm','height_cm','dpi','layout','overwrite','create_directory'},'exportgraphics');
    [directory,~,extension]=fileparts(path);
    extension=lower(extension);
    if ~ismember(extension,{'.png','.svg','.pdf'})
        error('Portable exportgraphics requires a PNG, SVG or PDF destination');
    end
    if ~isfolder(directory) && penta_plot_get(options,'create_directory',false)
        [ok,notice]=mkdir(directory);
        if ~ok, error('%s',notice); end
    end
    if ~isfolder(directory), error('Figure destination directory does not exist'); end
    overwrite=penta_plot_get(options,'overwrite',false);
    if isfile(path) && ~overwrite, error('Figure destination exists; set overwrite=1 explicitly'); end
    width=penta_plot_get(options,'width_cm',0);
    height=penta_plot_get(options,'height_cm',0);
    if xor(width>0,height>0) || ~all(isfinite([width,height])) || any([width,height]<0 | [width,height]>100)
        error('Set both positive figure dimensions, or omit both');
    end
    dpi=penta_plot_get(options,'dpi',150);
    if ~isfinite(dpi) || dpi~=fix(dpi) || dpi<36 || dpi>1200 || max(width,height)*dpi/2.54>16000
        error('Figure resolution exceeds the supported range');
    end
    layout=penta_plot_get(options,'layout','default');
    if ~ismember(layout,{'default','compact'}), error('Portable figure layout must be default or compact'); end
    tiles=getappdata(fig,'penta_plot_tiles');
    if strcmp(layout,'compact') && ~isempty(tiles) && isvalid(tiles)
        tiles.Padding='compact';
        tiles.TileSpacing='compact';
    end
    if width>0
        fig.Units='centimeters';
        position=fig.Position;
        fig.Position=[position(1:2),width,height];
        fig.PaperUnits='centimeters';
        fig.PaperPositionMode='manual';
        fig.PaperPosition=[0,0,width,height];
        fig.PaperSize=[width,height];
    end
    drawnow;
    for ax=reshape(findall(fig,'Type','axes'),1,[])
        if ~isempty(ax.Legend) && isgraphics(ax.Legend)
            penta_position_legend(ax,ax.Legend);
        end
    end
    temporary=[tempname(directory),extension];
    cleanup=onCleanup(@()penta_delete_plot_temp(temporary));
    print(fig,temporary,['-d',extension(2:end)],sprintf('-r%d',dpi));
    if overwrite, [ok,notice]=movefile(temporary,path,'f');
    elseif isfile(path), error('Figure destination exists; set overwrite=1 explicitly');
    else, [ok,notice]=movefile(temporary,path); end
    if ~ok, error('%s',notice); end
end

function penta_delete_plot_temp(path)
    if isfile(path), delete(path); end
end
)PENTA_M"
